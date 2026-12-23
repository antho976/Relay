# Land of a recipe's (relay-art's `world.terrain(name=)`) as a real Landscape in the open level: its 16-bit
# heights and the mask of each kind of ground, at the scale and place the export's manifest.json names. Runs
# before import_art.py and uses its words.
#
# Unreal 5.9 has LandscapeEditorSubsystem for this; 5.8.2 has nothing Python reaches, and says so. It is made
# only when asked for (`landscape`): it stands in somebody's level. The heights go into the Landscape's lowest
# edit layer as they are in the file, value for value; what a person sculpts in an edit layer above is added
# to them and stays. Sculpted in the lowest itself, that layer is theirs and is not written again.
import tempfile

GROUND = {"Rock": (0.16, 0.15, 0.14), "Soil": (0.13, 0.085, 0.05), "Grass": (0.05, 0.085, 0.025), "Flow": (0.09, 0.075, 0.055)}


def layout(points):
    """(components a side, sections in each, quads in a section) for so many points a side: the engine takes
    no other numbers. 16 components at most where it can be: a World Partition level takes no more."""
    quads, fits = points - 1, []
    for size in (63, 127, 255, 31, 15, 7):
        for sections in (1, 2):
            if quads % (size * sections) == 0:
                fits.append((quads // (size * sections), sections, size))
    fits = [one for one in fits if one[0] <= 32]
    return next((one for one in fits if one[0] <= 16), fits[0] if fits else None)


def our_ground():
    """M_ArtLand: a plain colour for each kind of ground, so that the masks are seen. A project has its own."""
    path = "/Game/Relay/M_ArtLand"
    if asset_exists(path):
        return load(path, "material")
    m = tools.create_asset("M_ArtLand", "/Game/Relay", unreal.Material, unreal.MaterialFactoryNew())
    color = edit.create_material_expression(m, unreal.MaterialExpressionLandscapeLayerBlend, -500, 0)
    layers = []
    for name in ("Rock", "Soil", "Grass", "Flow"):
        one = unreal.LayerBlendInput()
        # A stream's bed lies over what is there; the other three share the ground between them.
        for key, value in (("layer_name", name), ("blend_type", unreal.LandscapeLayerBlendType.LB_ALPHA_BLEND if name == "Flow" else unreal.LandscapeLayerBlendType.LB_WEIGHT_BLEND),
                           ("preview_weight", float(name == "Grass")), ("const_layer_input", unreal.Vector(*GROUND[name]))):
            one.set_editor_property(key, value)
        layers.append(one)
    color.set_editor_property("layers", layers)
    edit.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = edit.create_material_expression(m, unreal.MaterialExpressionConstant, -500, 400)
    rough.set_editor_property("r", 0.9)
    edit.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    bad = edit.recompile_material(m)
    if bad:
        say("wrong", "M_ArtLand does not compile: %s" % "; ".join(str(b) for b in bad)[:300])
    touch(m)
    say("new", "M_ArtLand")
    return m


class Ground(object):
    """One Landscape and its lowest edit layer, read and written as files: a big one has 16 million points."""
    def __init__(self, actor, by):
        self.actor, self.by = actor, by
        self.layer = str(actor.get_edit_layers()[0].get_layer_name())

    def digest(self, mask=None):
        """What stands in it, as the MD5 the file's own values have: 16 bits a height, 8 a weight."""
        at = os.path.join(tempfile.gettempdir(), "relay-land-%d.%s" % (os.getpid(), "r8" if mask else "r16"))
        try:
            if mask:
                self.by.export_weightmap_to_file(self.actor, self.layer, mask, at)
            else:
                self.by.export_heightmap_to_file(self.actor, self.layer, at)
            with open(at, "rb") as raw:
                return hashlib.md5(raw.read()).hexdigest()
        finally:
            if os.path.exists(at):
                os.remove(at)

    def put(self, file, mask=None):
        if mask:
            self.by.import_weightmap_from_file(self.actor, self.layer, mask, file)
        else:
            self.by.import_heightmap_from_file(self.actor, self.layer, file)

    def said(self, value=None):
        """What we wrote on it, as one of the actor's tags: an actor has no metadata as an asset has."""
        tags = [str(t) for t in self.actor.get_editor_property("tags")]
        if value is None:
            return next((json.loads(t[len("RelayLandSays "):]) for t in tags if t.startswith("RelayLandSays ")), None)
        self.actor.set_editor_property("tags", [t for t in tags if not t.startswith("RelayLandSays ")] + ["RelayLandSays " + json.dumps(value, sort_keys=True)])


def land(facts, by):
    """One Landscape made, or brought up to its files. Why not, in words."""
    name, masks = facts["name"], dict((mask["name"], mask) for mask in facts["masks"])
    mark_ = "RelayLand " + name
    actor = next((a for a in by.get_landscapes() if mark_ in [str(t) for t in a.get_editor_property("tags")]), None)
    chosen = load(ARGS["landscape"], "material") if isinstance(ARGS["landscape"], str) else None
    if actor is not None and by.get_landscape_resolution(actor).x != facts["points"]:
        if not ARGS.get("all"):
            return "the Landscape in the level has %d points a side and the file %d, and one cannot become the other. all: true takes it away and makes a new one; what was sculpted on it goes with it" % (by.get_landscape_resolution(actor).x, facts["points"])
        by.delete_landscape(actor)
        actor = None
    new = actor is None
    if new:
        way = layout(facts["points"])
        if way is None:
            return "no Landscape has %d points a side. Give terrain() res=505, 1009, 2017 or 4033" % facts["points"]
        middle = [at + (facts["points"] - 1) * size / 2 for at, size in zip(facts["at"][:2], facts["scale"][:2])] + [facts["at"][2]]
        actor = by.create_landscape(unreal.Vector(*middle), unreal.Rotator(), unreal.Vector(*facts["scale"]), unreal.IntPoint(way[0], way[0]), way[1], way[2], chosen or our_ground())
        actor.set_actor_label(name)
        actor.set_editor_property("tags", [mark_])
    ground = Ground(actor, by)
    was = ground.said() or {"left": {}, "at": facts["at"], "scale": facts["scale"]}
    for mask in masks:
        if mask not in [str(n) for n in actor.get_target_layer_names()]:
            actor.add_target_layer(mask)
        if actor.get_target_layer_info(mask) is None:
            path = "%s/%s_LayerInfo" % (into, mask)
            if asset_exists(path):
                info = load(path, "layer info")
            else:
                info = by.create_target_layer_info(mask, into)
                # A stream runs over rock and grass alike; the others make way for each other.
                info.set_blend_method(unreal.LandscapeTargetLayerBlendMethod.NONE if mask == "Flow" else unreal.LandscapeTargetLayerBlendMethod.FINAL_WEIGHT_BLENDING)
                touch(info)
                say("new", short(path))
            actor.set_target_layer_info(mask, info)
    if chosen is not None and not new and actor.get_editor_property("landscape_material") != chosen:
        actor.set_editor_property("landscape_material", chosen)
    left, wrote, kept = dict(was["left"]), [], []
    for mask, one in [(None, facts)] + sorted(masks.items()):
        key = mask or "Height"
        now = None if new else ground.digest(mask)
        if now == one["raw"]:
            left[key] = now
            continue
        if not new and not ARGS.get("all") and now != left.get(key):
            kept.append("its heights" if mask is None else "where its %s is" % mask.lower())
            continue
        ground.put(one["file"], mask)
        left[key] = ground.digest(mask)
        wrote.append(key)
        if left[key] != one["raw"]:
            say("wrong", "%s: %s in the level is not what is in %s" % (name, key, os.path.basename(one["file"])))
    # Moved or sized in the level it stays so, and goes by as much as the file's own changed.
    for key, get, put in (("scale", actor.get_actor_scale3d, actor.set_actor_scale3d), ("at", actor.get_actor_location, lambda v: actor.set_actor_location(v, False, False))):
        if not new and was[key] != facts[key]:
            here = vec(get())
            put(unreal.Vector(*(facts[key] if all(abs(a - b) < 0.01 for a, b in zip(here, was[key])) else here if key == "scale" else add(here, sub(facts[key], was[key])))))
            wrote.append(key)
    if new or wrote:
        ground.said({"left": left, "at": facts["at"], "scale": facts["scale"]})
    say("new" if new else "renewed" if wrote else "unchanged", "the Landscape %s" % name)
    if kept:
        say("kept", "%s: %s, sculpted or painted in Unreal in its lowest edit layer. all: true puts the file's back; what is done in an edit layer above it stays either way" % (name, " and ".join(kept)))
    size = vec(actor.get_actor_scale3d())
    checked[name] = {"points": by.get_landscape_resolution(actor).x, "size_m": rnd([(facts["points"] - 1) * s / 100 for s in size[:2]], 2), "high_m": round(size[2] * 512 / 100, 2), "as_the_file": sorted(key for key, one in [("Height", facts)] + list(masks.items()) if left.get(key) == one["raw"] and key not in kept)}
    return None


def lands():
    if ARGS.get("landscape") and not ARGS.get("lands"):
        say("failed", "landscape: no land for one is beside these files. Give the recipe's world.terrain() a name=, and bring its export")
    for facts in ARGS.get("lands") or []:
        about = "%d points a side, %g m wide and %g m high" % (facts["points"], facts["size_m"], facts["high_m"])
        if not ARGS.get("landscape"):
            say("notes", "%s is written as an Unreal Landscape too (%s): landscape: true makes it one in the open level" % (facts["name"], about))
            continue
        by = unreal.get_editor_subsystem(unreal.LandscapeEditorSubsystem) if hasattr(unreal, "LandscapeEditorSubsystem") else None
        clean = dirty_map_packages()
        try:
            why = land(facts, by) if by else "this Unreal has no way for a script to make a Landscape, 5.9 has. By hand: Landscape mode, Manage, New, Import from File, %s, scale %s, location %s; the masks beside it are its layers" % (facts["file"], facts["scale"], facts["at"])
        except RuntimeError as error:
            why = str(error)
        if why:
            say("failed", "%s: %s" % (facts["name"], why))
        elif "the Landscape %s" % facts["name"] not in answer["unchanged"]:
            say("notes", "the Landscape %s stands in the open level, which is not saved: look at it, then save the level" % facts["name"])
            hold.dirty |= dirty_map_packages() - clean  # said
