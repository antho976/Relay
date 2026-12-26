# What burns in a thing lights what is round it. A mesh alone cannot hold a lamp, and the little a flame's own face gives is lost
# among the engine's bounced light, so a static mesh with a flame of ours also gets
#   BP_X          an actor to put in a level: the mesh, and a point light where the flame is, as strong and as warm as it burns
# SM_X by itself still glows, and lights nothing.


def shaded_by_none(mesh, slot):
    """A flame throws no shadow: the lamp stands inside it, and would light nothing."""
    by = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    names = [name for name, _ in slots(mesh)]
    for lod in range(by.get_lod_count(mesh)):
        for section in range(mesh.get_num_sections(lod)):
            if slot in names and by.get_lod_material_slot(mesh, lod, section) == names.index(slot):
                by.enable_section_cast_shadow(mesh, False, lod, section)


def burning(mesh, facts, folder):
    """BP_X for a mesh with flames: made once, its lights set again when the file says otherwise, and left alone once somebody changed them."""
    flames = [m["flame"] for m in facts["materials"] if m.get("flame")]
    if not flames or facts["kind"] != "static":
        return
    path = "%s/BP_%s" % (folder, facts["name"][3:] if facts["name"].startswith("SM_") else facts["name"])
    said = json.dumps(flames, sort_keys=True)
    by, lib_ = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem), unreal.SubobjectDataBlueprintFunctionLibrary
    if asset_exists(path):
        bp = load(path)
        if kind(bp) != "Blueprint" or not tag(bp, "RelaySays"):
            say("notes", "%s is there and was not made here: it is left as it is" % short(path))
            return
        if tag(bp, "RelaySays") != said:
            say("kept", "%s: its flame is another now; delete it and import again for a new one" % short(path))
        else:
            answer["unchanged"].append(short(path))
        return
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", unreal.Actor)
    bp = tools.create_asset(short(path), folder, unreal.Blueprint, factory)

    def part(cls, name, under):
        ask = unreal.AddNewSubobjectParams()
        for key, value in dict(parent_handle=under, new_class=cls, blueprint_context=bp).items():
            ask.set_editor_property(key, value)
        handle, why = by.add_new_subobject(ask)
        if not lib_.is_handle_valid(handle):
            raise RuntimeError("no %s could be added to %s: %s" % (name, short(path), why))
        by.rename_subobject(handle, name)
        return handle, lib_.get_object_for_blueprint(lib_.get_data(handle), bp)

    body, mesh_ = part(unreal.StaticMeshComponent, "Mesh", by.k2_gather_subobject_data_for_blueprint(bp)[0])
    mesh_.set_editor_property("static_mesh", mesh)
    for n, flame in enumerate(flames):
        shaded_by_none(mesh, flame["slot"])
        _, light = part(unreal.PointLightComponent, "Flame%s" % (n + 1 if n else ""), body)
        # It gives no shine of its own: what is mirrored is the flame, and a lamp's tube beside it would be a second one.
        most = max(max(flame["glows"]), 1e-6)
        for key, value in dict(relative_location=unreal.Vector(*flame["at"]), mobility=unreal.ComponentMobility.MOVABLE, intensity_units=unreal.LightUnits.CANDELAS, intensity=flame["candela"], light_color=unreal.Color(*[int(round(255 * (c / most) ** (1 / 2.2))) for c in reversed(flame["glows"])] + [255]),
                               source_radius=flame["wide"] / 2, source_length=flame["high"] / 2, attenuation_radius=max(300.0, flame["high"] * 80), cast_shadows=True, specular_scale=0.0).items():
            light.set_editor_property(key, value)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    tag(bp, "RelaySays", said)
    touch(bp)
    say("new", short(path))
