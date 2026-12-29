# A place of a recipe's (relay-art's `world.place`) stood up in the open level: what is put, its copies as
# instances, its sky, sun, light and fog, its mist, and a camera where its picture was taken from. The export's
# manifest.json has all of it in Unreal's numbers. Runs before import_art.py and uses its words.
#
# It is done only when asked for: `place: true` in the open level, which is somebody's and is not saved here, or
# `place: "/Game/Maps/Vale"` in a level of its own, made or opened, and saved. All of ours has a tag. What a person
# moved, painted or erased since stays theirs; where a level has a sun, a sky or a fog of its own, none of ours comes
# beside it.
import array, hashlib

PUT = "RelayPlace "


class Ours(object):
    """What of a place stands in the level already: actors by the word after the scene's name in their tag."""
    def __init__(self, scene):
        self.scene, self.all = scene, {}
        for actor in actor_subsystem().get_all_level_actors():
            for t in [str(t) for t in actor.get_editor_property("tags")]:
                if t.startswith(PUT + scene + " "):
                    self.all[t[len(PUT + scene) + 1:]] = actor
        self.seen, self.counts = set(), dict((k, 0) for k in ("new", "renewed", "unchanged", "kept", "removed"))

    def said(self, actor, value=None):
        """What we last did to it, as one of its tags: an actor has no metadata as an asset has."""
        had = [str(t) for t in actor.get_editor_property("tags")]
        if value is None:
            return next((json.loads(t[len("RelayPlaceSays "):]) for t in had if t.startswith("RelayPlaceSays ")), {})
        actor.set_editor_property("tags", [t for t in had if not t.startswith("RelayPlaceSays ")] + ["RelayPlaceSays " + json.dumps(value, sort_keys=True)])

    def one(self, key, make, label):
        """The actor of that word, and whether it is new."""
        self.seen.add(key)
        actor = self.all.get(key)
        if actor is not None:
            return actor, False
        actor = make()
        if actor is None:
            raise RuntimeError("the level took no %s" % label)
        actor.set_editor_property("tags", [PUT + self.scene + " " + key])
        actor.set_actor_label(label)
        actor.set_folder_path(self.scene)
        self.all[key] = actor
        return actor, True

    def count(self, what):
        self.counts[what] += 1


def open_the_map():
    """The level the place is to stand in, when it is one of its own. Before anything else: what the open level shows is
    held against it at the end. Unsaved work in the one that is open now is not thrown away for it."""
    path = ARGS.get("place")
    if not isinstance(path, str) or not ARGS.get("scenes") or editor_map_package() == path:
        return
    dirty = sorted(dirty_map_packages())
    if dirty:
        ARGS["place"] = None
        say("failed", "place: %s has changes that are not saved, so %s was not opened: save it first" % (", ".join(dirty[:3]), path))
        return
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not (levels.load_level(path) if asset_exists(path) else levels.new_level(path)):
        ARGS["place"] = None
        say("failed", "place: the engine could not %s %s" % ("open" if asset_exists(path) else "make", path))


def keep_the_map():
    """A level of the place's own is saved with it."""
    path = ARGS.get("place")
    if isinstance(path, str) and ARGS.get("scenes") and editor_map_package() == path and not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level():
        say("notes", "%s could not be saved: it is changed in the open editor alone" % path)


def stands_at(actor):
    q = actor.get_actor_rotation().quaternion()
    return [round(x, 2) for x in vec(actor.get_actor_location())], [round(x, 4) for x in (q.x, q.y, q.z, q.w)]


def same_place(a, b):
    """A quaternion and its opposite are one turn."""
    turn = min(max(abs(x - s * y) for x, y in zip(a[1], b[1])) for s in (1, -1))
    return max(abs(x - y) for x, y in zip(a[0], b[0])) < 0.5 and turn < 0.002


def put_at(actor, at, quat):
    actor.set_actor_location_and_rotation(unreal.Vector(*at), unreal.Quat(*quat).rotator(), False, True)


def shows_again(part, mesh):
    """Gives a thing its mesh back. A level that was loaded while the asset was gone shows nothing there, also once it is back."""
    lost = part is not None and part.get_editor_property("static_mesh") is None
    if lost:
        part.set_static_mesh(mesh)
    return lost


def put_all(ours, puts):
    """Each thing where the recipe has it."""
    nth = {}
    marks_ = set(facts["name"] for facts in ARGS["models"] if any((m.get("special") or {}).get("kind") in DECALS for m in facts["materials"]))
    for put in puts:
        nth[put["asset"]] = nth.get(put["asset"], 0) + 1
        key = "%s#%d" % (put["asset"], nth[put["asset"]])
        mesh = the_mesh(put["asset"])
        if mesh is None:
            continue
        where = (put["location"], put["quat"])
        spawn = lambda: actor_subsystem().spawn_actor_from_object(mesh, unreal.Vector(*where[0]), unreal.Quat(*where[1]).rotator())
        actor, new = ours.one(key, spawn, put["asset"] if nth[put["asset"]] == 1 else key.replace("#", "_"))
        had = ours.said(actor)
        if not new and shows_again(next(iter(actor.get_components_by_class(unreal.StaticMeshComponent)), None), mesh):
            ours.count("renewed")
            continue
        if not new and had.get("at") and not same_place(had["at"], stands_at(actor)) and not ARGS.get("all"):
            ours.count("kept")
            continue
        if not new and had.get("asked") and same_place(had["asked"], where) and same_place(had["at"], stands_at(actor)):
            ours.count("unchanged")
            continue
        put_at(actor, *where)
        if new and put["asset"] in marks_:
            # A shot is to hit the wall, and not the blood on it.
            for part in actor.get_components_by_class(unreal.StaticMeshComponent):
                part.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        ours.said(actor, {"asked": where, "at": stands_at(actor)})
        ours.count("new" if new else "renewed")


def the_mesh(name):
    """The static mesh a file of this call became: beside the others, or where somebody moved it."""
    found = founds.get(name) or {}
    path = next((p for p, d in found.items() if short(p) == name and class_name(d) == "StaticMesh"), "%s/%s" % (into, name))
    mesh = unreal.load_asset(path) if asset_exists(path) else None
    if not isinstance(mesh, unreal.StaticMesh):
        say("failed", "%s is no static mesh of the game, so the place goes without it. Bring the whole recipe, without assets" % name)
        return None
    return mesh


def add_component(actor, cls):
    """A component that stays with an actor of the level, as Add in its Details makes one."""
    by, lib_ = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem), unreal.SubobjectDataBlueprintFunctionLibrary
    root = by.k2_gather_subobject_data_for_instance(actor)[0]
    asked = unreal.AddNewSubobjectParams()
    asked.set_editor_property("parent_handle", root)
    asked.set_editor_property("new_class", cls)
    handle, why = by.add_new_subobject(asked)
    made = lib_.get_object(lib_.get_data(handle)) if lib_.is_handle_valid(handle) else None
    if made is None:
        raise RuntimeError("no %s could be added: %s" % (cls.__name__, why))
    return made


def copies_all(ours, copies):
    """The many: one actor for each kind, one component that draws them all at once."""
    for one in copies:
        mesh = the_mesh(one["asset"])
        if mesh is None:
            continue
        key = "copies " + one["asset"]
        actor, new = ours.one(key, lambda: actor_subsystem().spawn_actor_from_class(unreal.Actor, unreal.Vector(0, 0, 0), unreal.Rotator()), "%s_%s" % (ours.scene, one["asset"]))
        many = next(iter(actor.get_components_by_class(unreal.InstancedStaticMeshComponent)), None)
        had, here = ours.said(actor), many.get_instance_count() if many else 0
        if not new and many and had.get("n") not in (None, here) and not ARGS.get("all"):
            say("kept", "%s: %d %s in the level, %d written; somebody added or erased some. all: true puts the recipe's back" % (ours.scene, here, one["asset"], had["n"]))
            ours.count("kept")
            continue
        if not new and many and had.get("md5") == one["md5"] and here == one["n"]:
            ours.count("renewed" if shows_again(many, mesh) else "unchanged")
            continue
        if many is None:
            many = add_component(actor, unreal.InstancedStaticMeshComponent)
        many.set_static_mesh(mesh)
        large = max(vec(mesh.get_bounds().box_extent)) * 2 / 100  # metres
        settle(many, large)
        many.clear_instances()
        row = array.array("f")
        with open(one["file"], "rb") as raw:
            row.frombytes(raw.read())
        if sys.byteorder == "big":
            row.byteswap()
        places, wide = [], 10
        for n in range(0, len(row), wide):
            t = unreal.Transform()
            t.translation, t.rotation, t.scale3d = unreal.Vector(*row[n:n + 3]), unreal.Quat(*row[n + 3:n + 7]), unreal.Vector(row[n + 7], row[n + 7], row[n + 7])
            places.append(t)
        many.add_instances(places, False, True)
        # How much lighter and warmer each is than the next: the two numbers our materials read.
        many.set_num_custom_data_floats(2)
        for n in range(len(places)):
            many.set_custom_data_value(n, 0, row[n * wide + 8], False)
            many.set_custom_data_value(n, 1, row[n * wide + 9], n == len(places) - 1)
        if many.get_instance_count() != one["n"]:
            say("wrong", "%s: %d of %d %s stand in the level" % (ours.scene, many.get_instance_count(), one["n"], one["asset"]))
        ours.said(actor, {"md5": one["md5"], "n": many.get_instance_count()})
        ours.count("new" if new else "renewed")


def settle(many, large):
    """What a small thing may not cost: far off it is not drawn, and it does not stop feet or light."""
    many.set_editor_property("mobility", unreal.ComponentMobility.STATIC)
    if large < 1.5:
        many.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        many.set_cull_distances(int(max(60.0, large * 220) * 100), int(max(80.0, large * 300) * 100))
        many.set_editor_property("affect_distance_field_lighting", False)
    # Wind moves nothing that is only a few points high.
    many.set_editor_property("world_position_offset_disable_distance", int(max(30.0, large * 40) * 100))


def standing(cls, ours):
    """One of the level's own of that class, which is not ours."""
    mine = set(a.get_path_name() for a in ours.all.values())
    return next((a for a in actor_subsystem().get_all_level_actors() if isinstance(a, cls) and a.get_path_name() not in mine), None)


NIGHT = (2.6, (0.50, 0.72, 1.0, 1.0))
CLEAR = 900.0  # cm: air so near is not seen


def night(sky):
    return max(sky["sun"]["lux"]) < 0.2


def haze(sky):
    """The fog's own colour. The recipe's is that of the open sky all round; under trees and walls the air is lit by a part of that alone, and
    hung there it lay as milk before every shadow. A low sun warms the air toward itself alone (`sunward` says that); all of it warm is a
    sepia filter, and nothing far is cool beside what is lit. By night it is the blue of what little light there is."""
    fog, shade = sky["fog"]["light"], sky.get("shade") or sky["fog"]["light"]
    own = 0.45 - 0.20 * max(0.0, 1.0 - abs(sky["sun"]["way"][2]) / 0.35)
    return [f * c for f, c in zip(fog, (0.62, 0.92, 1.45))] if night(sky) else [own * f + (1.0 - own) * s for f, s in zip(fog, shade)]


def light(ours, sky):
    """The sky's picture on a sphere, its sun, the light of the sky itself, and the fog far things go into."""
    owns = [("sky", (unreal.SkyAtmosphere, "SkyAtmosphere")), ("sun", (unreal.DirectionalLight, "sun")), ("skylight", (unreal.SkyLight, "sky light")), ("fog", (unreal.ExponentialHeightFog, "fog"))]
    others = dict((key, standing(cls, ours)) for key, (cls, _) in owns)
    left = ["%s (%s)" % (what, others[key].get_actor_label()) for key, (_, what) in owns if others[key] is not None]
    if left:
        say("notes", "%s: the level has its own %s, so the place's was left out. Delete it and call again for the recipe's" % (ours.scene, ", ".join(left)))
    spawn = lambda cls, at=(0, 0, 0): lambda: actor_subsystem().spawn_actor_from_class(cls, unreal.Vector(*at), unreal.Rotator())
    sun, wide = sky["sun"], 0
    whole = hashlib.md5(json.dumps([sky, GLARE, NIGHT, CLEAR], sort_keys=True).encode()).hexdigest()

    def fresh(key, cls, label, at=(0, 0, 0)):
        """The actor to set, or None where it is as we left it, or another does its work."""
        if others.get(key) is not None:
            return None
        actor, new = ours.one(key, spawn(cls, at), label)
        if not new and ours.said(actor).get("sky") == whole and not ARGS.get("all"):
            ours.count("unchanged")
            return None
        ours.said(actor, {"sky": whole})
        ours.count("new" if new else "renewed")
        return actor

    def component(actor, cls):
        return actor.get_components_by_class(cls)[0]

    actor = fresh("sun", unreal.DirectionalLight, ours.scene + "_Sun")
    if actor:
        c, most = component(actor, unreal.DirectionalLightComponent), max(max(sun["lux"]), 1e-4)
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        actor.set_actor_rotation(unreal.MathLibrary.make_rot_from_x(unreal.Vector(*sun["way"])), True)
        c.set_intensity(most)
        c.set_light_color(unreal.LinearColor(*([x / most for x in sun["lux"]] + [1.0])), True)
        c.set_editor_property("light_source_angle", sun["angle"])
        # The picture is the sky: this sun draws no second one.
        c.set_editor_property("atmosphere_sun_light", False)
        c.set_editor_property("volumetric_scattering_intensity", 1.0)
    actor = fresh("sky", unreal.StaticMeshActor, ours.scene + "_Sky")
    if actor:
        ball = load("/Engine/EngineSky/SM_SkySphere", "engine mesh")
        c = component(actor, unreal.StaticMeshComponent)
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        c.set_static_mesh(ball)
        c.set_material(0, sky_material(ours.scene, sky))
        actor.set_actor_scale3d(unreal.Vector(*[AFAR / max(vec(ball.get_bounds().box_extent))] * 3))
        c.set_cast_shadow(False)
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    elif others.get("sky") is None:
        sky_material(ours.scene, sky)  # as it is, but for a picture it lost
    actor = fresh("skylight", unreal.SkyLight, ours.scene + "_SkyLight")
    if actor:
        c = component(actor, unreal.SkyLightComponent)
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        c.set_editor_property("real_time_capture", True)
        c.set_editor_property("lower_hemisphere_is_black", False)
        if night(sky):
            # What the sky's picture has of light by night is less than an eye used to the dark makes of it, and grey: shade is cool, and nothing in it black.
            c.set_intensity(NIGHT[0])
            c.set_light_color(unreal.LinearColor(*NIGHT[1]))
        c.recapture_sky()
    fog = sky.get("fog")
    actor = fresh("fog", unreal.ExponentialHeightFog, ours.scene + "_Fog", (0, 0, fog["height"])) if fog else None
    if actor:
        actor.set_actor_location(unreal.Vector(0, 0, fog["height"]), False, True)
        c = component(actor, unreal.ExponentialHeightFogComponent)
        lit = lambda rgb: unreal.LinearColor(*(rgb + [1.0]))
        for key, value in (("fog_density", fog["density"]), ("fog_height_falloff", fog["falloff"]), ("fog_inscattering_luminance", lit(haze(sky))), ("directional_inscattering_luminance", lit(fog["sunward"])),
                           ("directional_inscattering_exponent", fog["narrow"]), ("directional_inscattering_start_distance", 0.0), ("fog_max_opacity", 1.0), ("start_distance", CLEAR),
                           # The sky's picture has its own haze.
                           ("fog_cutoff_distance", AFAR * 0.5), ("enable_volumetric_fog", fog["rays"] > 0), ("volumetric_fog_scattering_distribution", 0.6), ("volumetric_fog_distance", 20000.0)):
            c.set_editor_property(key, value)
        low = fog.get("mist")
        second = c.get_editor_property("second_fog_data")
        for key, value in (("fog_density", low["density"] if low else 0.0), ("fog_height_falloff", low["falloff"] if low else 0.2), ("fog_height_offset", low["offset"] if low else 0.0)):
            second.set_editor_property(key, value)
        c.set_editor_property("second_fog_data", second)
    gets_used(ours, whole)


# EV100 of what is seen, and by how many stops it is shown lighter than middle grey. The eye of the recipe's own picture
# (relay-art/src/render/meter.rs) goes half the way there, three stops at most: night stays night and snow stays white.
EYE = ((-16, -13.526), (-5.6, -3.126), (3.4, 1.374), (10, 7.974))


def eye_curve():
    """The curve the engine's own metering reads that from, beside our materials: one for all places."""
    name = "C_Art_Eye"
    path = "%s/%s" % (PARENT.rsplit("/", 1)[0], name)
    if asset_exists(path):
        return load(path, "curve")
    rows = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_intermediate_dir()), name + ".csv")
    with open(rows, "w") as out:
        out.write("".join("%g,%g\n" % row for row in EYE))
    how = unreal.CSVImportSettings()
    how.set_editor_property("import_type", unreal.CSVImportType.ECSV_CURVE_FLOAT)
    how.set_editor_property("import_curve_interp_mode", unreal.RichCurveInterpMode.RCIM_LINEAR)
    factory, task = unreal.CSVImportFactory(), unreal.AssetImportTask()
    factory.set_editor_property("automated_import_settings", how)
    for key, value in (("filename", rows), ("destination_path", path.rsplit("/", 1)[0]), ("destination_name", name), ("automated", True), ("save", False), ("factory", factory)):
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    os.remove(rows)
    curve = load(path, "curve") if asset_exists(path) else None
    if curve is not None:
        say("new", name)
        touch(curve)
    return curve


def gets_used(ours, whole):
    """How light the place is shown. The engine by itself makes every view as light as every other: night a grey day."""
    theirs = next((a for a in actor_subsystem().get_all_level_actors() if isinstance(a, unreal.PostProcessVolume) and a.get_editor_property("unbound") and a.get_path_name() not in set(b.get_path_name() for b in ours.all.values())), None)
    if theirs is not None:
        say("notes", "%s: %s says how light the whole level is shown, so the place's own was left out" % (ours.scene, theirs.get_actor_label()))
        return
    said = {"look": whole, "eye": EYE, "as": LOOK}
    said = hashlib.md5(json.dumps(said, sort_keys=True).encode()).hexdigest()
    actor, new = ours.one("look", lambda: actor_subsystem().spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0), unreal.Rotator()), ours.scene + "_Look")
    if not new and ours.said(actor).get("look") == said and not ARGS.get("all"):
        ours.count("unchanged")
        return
    actor.set_editor_property("unbound", True)
    s, curve = actor.get_editor_property("settings"), eye_curve()
    # Its limits are luminances, or EV100 in a project that says so.
    wide = unreal.SystemLibrary.get_console_variable_int_value("r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange")
    least, most = (-12.0, 16.0) if wide else (0.0001, 512.0)
    for key, value in (("auto_exposure_method", unreal.AutoExposureMethod.AEM_HISTOGRAM), ("auto_exposure_bias", 0.5), ("auto_exposure_bias_curve", curve), ("auto_exposure_min_brightness", least), ("auto_exposure_max_brightness", most)) + LOOK:
        if not has(s, "override_" + key):
            continue
        s.set_editor_property("override_" + key, True)
        s.set_editor_property(key, unreal.Vector4(*value) if isinstance(value, tuple) else value)
    actor.set_editor_property("settings", s)
    ours.said(actor, {"look": said})
    ours.count("new" if new else "renewed")


# A dark foreground is opened and a bright sky held, as in the recipe's picture (render/local.rs), and only what shines glares.
LOOK = (("auto_exposure_low_percent", 10.0), ("auto_exposure_high_percent", 85.0), ("local_exposure_highlight_contrast_scale", 0.75), ("local_exposure_shadow_contrast_scale", 0.68), ("bloom_intensity", 0.5), ("vignette_intensity", 0.25),
        # Shade goes to the sky's colour and light to the sun's: warm against cool, in any place.
        ("color_gain_shadows", (0.93, 1.0, 1.10, 1.0)), ("color_gain_highlights", (1.04, 1.0, 0.94, 1.0)), ("color_contrast", (1.0, 1.0, 1.0, 1.05)), ("color_saturation", (1.0, 1.0, 1.0, 0.94)))


AFAR = 4000000.0  # cm: how far off the sky's picture stands


# The render draws the glare round a clear sun itself, and holds its disc to what a file can. The engine's glare comes from how
# bright the disc is, and at the file's hundreds a low sun is a white dot.
GLARE = 20.0


def sky_material(scene, sky):
    name = sky["file"][2:].rsplit(".", 1)[0]
    way = [-x for x in sky["sun"]["way"]]
    said = {"name": name, "bare": False, "color": [1, 1, 1, 1], "rough": 1.0, "metal": 0.0, "glows": [0, 0, 0], "pictures": {}, "dark": False, "two_sided": True, "alpha": "OPAQUE", "cutoff": 0.5,
            "special": {"kind": "Sky", "Sun": way, "Disc": [GLARE * c if sky["sun"]["angle"] < 1.5 else c for c in sky["sun"]["disc"]], "Bright": 1.0, "maps": {"Sky": sky["file"].rsplit(".", 1)[0]}}}
    given, ARGS["material"] = ARGS.get("material"), None  # the project's parent is for things, not for a sky
    try:
        return instance(said, into, scene)
    finally:
        ARGS["material"] = given


# A lamp in damp air has light round it, its shadows have no hard edge, and what it lights lights the rest of the street.
SOFT = {"air": 2.5, "bounce": 1.6, "wide": 14.0}


def lamps(ours, lights):
    """What shines in the recipe lights the level: a glowing surface alone does so only faintly, and not the fog."""
    for n, one in enumerate(lights):
        flat = "way" in one
        cls = unreal.RectLight if flat else unreal.PointLight
        turn = unreal.MathLibrary.make_rot_from_x(unreal.Vector(*one["way"])) if flat else unreal.Rotator()
        # Of its own kind each: a lamp that became a window is another actor.
        actor, new = ours.one("%s#%d" % ("window" if flat else "lamp", n + 1), lambda: actor_subsystem().spawn_actor_from_class(cls, unreal.Vector(*one["location"]), turn), "%s_Light_%d" % (ours.scene, n + 1))
        one = dict(one, soft=SOFT)
        if not new and ours.said(actor).get("lamp") == one and not ARGS.get("all"):
            ours.count("unchanged")
            continue
        actor.set_actor_location_and_rotation(unreal.Vector(*one["location"]), turn, False, True)
        c = actor.get_components_by_class(unreal.LocalLightComponent)[0]
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
        c.set_intensity(one["candela"])
        c.set_light_color(unreal.LinearColor(*(one["color"] + [1.0])), True)
        # The shine of it in wet stone is there already, from the thing itself.
        for key, value in [("attenuation_radius", one["reach"]), ("cast_shadows", bool(one.get("shadow"))), ("specular_scale", 0.35), ("volumetric_scattering_intensity", SOFT["air"]), ("indirect_lighting_intensity", SOFT["bounce"])] + ([("source_width", one["size"][0]), ("source_height", one["size"][1])] if flat else [("source_radius", one["size"][0]), ("soft_source_radius", max(one["size"][0], SOFT["wide"]))]):
            if has(c, key):
                c.set_editor_property(key, value)
        ours.said(actor, {"lamp": one})
        ours.count("new" if new else "renewed")


def mists(ours, clouds):
    """Spray where water comes down, as local fog. 5 m is what one is wide of itself."""
    for n, mist in enumerate(clouds):
        actor, new = ours.one("mist#%d" % (n + 1), lambda: actor_subsystem().spawn_actor_from_class(unreal.LocalFogVolume, unreal.Vector(*mist["location"]), unreal.Rotator()), "%s_Mist_%d" % (ours.scene, n + 1))
        if not new and ours.said(actor).get("mist") == mist and not ARGS.get("all"):
            ours.count("unchanged")
            continue
        actor.set_actor_location(unreal.Vector(*mist["location"]), False, True)
        actor.set_actor_scale3d(unreal.Vector(*[mist["radius"] / 500.0] * 3))
        c = actor.get_components_by_class(unreal.LocalFogVolumeComponent)[0]
        # What a way through its middle stops there is what it stops in the recipe's picture.
        for key, value in (("radial_fog_extinction", mist["much"] * 80.0 / mist["radius"]), ("height_fog_extinction", 0.0), ("fog_phase_g", 0.45), ("fog_albedo", unreal.LinearColor(0.95, 0.97, 1.0, 1.0))):
            c.set_editor_property(key, value)
        ours.said(actor, {"mist": mist})
        ours.count("new" if new else "renewed")


def look(ours, eye):
    """A camera where the recipe's picture is taken from: ue_capture through it is held against the render."""
    turn = unreal.MathLibrary.find_look_at_rotation(unreal.Vector(*eye["location"]), unreal.Vector(*eye["look"]))
    actor, new = ours.one("eye", lambda: actor_subsystem().spawn_actor_from_class(unreal.CameraActor, unreal.Vector(*eye["location"]), turn), ours.scene + "_Eye")
    had = ours.said(actor)
    if not new and (had.get("eye") == eye or not same_place(had["at"], stands_at(actor))) and not ARGS.get("all"):
        ours.count("unchanged" if had.get("eye") == eye else "kept")
        return
    actor.set_actor_location_and_rotation(unreal.Vector(*eye["location"]), turn, False, True)
    actor.get_components_by_class(unreal.CameraComponent)[0].set_editor_property("field_of_view", eye["fov"])
    ours.said(actor, {"eye": eye, "at": stands_at(actor)})
    ours.count("new" if new else "renewed")


def places():
    if ARGS.get("place") and not ARGS.get("scenes"):
        say("failed", "place: no world.place() is beside these files. Export the whole recipe, without assets")
    for facts in ARGS.get("scenes") or []:
        name, many = facts["scene"], sum(one["n"] for one in (facts.get("copies") or []))
        if not ARGS.get("place"):
            if not any(said.startswith("place: ") for said in answer["failed"]):
                say("notes", "%s is a place: %d things, %d copies%s. place: \"/Game/Maps/%s\" makes a level of it, place: true stands it up in the open one" % (name, len(facts["puts"]), many, " and a sky" if facts.get("sky") else "", name))
            continue
        clean, ours = dirty_map_packages(), Ours(name)
        real = ARGS.get("landscape") and ARGS.get("lands")
        # A Landscape of an earlier call and the land's mesh in one place show through each other.
        # It is ours by its tag, called by the land or by the place; somebody may have sculpted on it, so it is put out of sight and not taken away.
        called = set(["RelayLand " + name, "RelayLand " + facts["land"].split("_", 1)[-1]] + ["RelayLand " + one["name"] for one in ARGS.get("lands") or []])
        stands = [a for a in actor_subsystem().get_all_level_actors() if called & set(str(t) for t in a.get_editor_property("tags"))]
        for one in stands:
            if one.root_component.get_editor_property("visible") != bool(real):
                one.root_component.set_visibility(bool(real), True)
                one.set_actor_hidden_in_game(not real)
                one.set_actor_enable_collision(bool(real))
                if not real:
                    say("notes", "%s: the Landscape %s of an earlier call lay where the land's mesh lies, and is hidden now. landscape: true shows it again" % (name, one.get_actor_label()))
        try:
            put_all(ours, [put for put in facts["puts"] if not (real and put["asset"] == facts["land"])])
            copies_all(ours, facts.get("copies") or [])
            if facts.get("sky"):
                light(ours, facts["sky"])
            mists(ours, facts.get("mist") or [])
            lamps(ours, facts.get("lights") or [])
            if facts.get("eye"):
                look(ours, facts["eye"])
        except RuntimeError as error:
            say("failed", "%s: %s" % (name, error))
        # What the recipe has no more goes, but not what somebody has moved.
        for key, actor in sorted(ours.all.items()):
            if key in ours.seen or key in ("sun", "sky", "skylight", "fog", "look"):
                continue
            at = ours.said(actor).get("at")
            if at and not same_place(at, stands_at(actor)):
                ours.count("kept")
                continue
            # What it showed is not lost: it is not to stand there any more.
            gone = actor.get_path_name()
            hold.level = dict((at, one) for at, one in hold.level.items() if one[0].get_path_name() != gone)
            actor_subsystem().destroy_actor(actor)
            ours.count("removed")
        counts = dict((k, n) for k, n in ours.counts.items() if n)
        checked[name] = dict(counts, copies=many)
        changed = any(counts.get(k) for k in ("new", "renewed", "removed"))
        say("new" if counts.get("new") and not counts.get("unchanged") else "renewed" if changed else "unchanged", "the place %s" % name)
        if counts.get("kept"):
            say("kept", "%s: %d actors stand where somebody put them. all: true has them where the recipe says" % (name, counts["kept"]))
        if changed and not isinstance(ARGS["place"], str):
            say("notes", "the place %s stands in the open level, which is not saved: look through %s_Eye, then save the level" % (name, name))
        hold.dirty |= dirty_map_packages() - clean  # said, or saved with it
