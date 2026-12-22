# What ue_model needs of the editor for a screen drawn on the Design tab, beside the widgets, which are made
# by toolset calls (unreal_ui.rs). look: what is there, the game's fonts, the pictures brought in.
# finish: what Relay made is written on the asset, which is saved, its text styles kept as a table,
# and a picture of it.
import os
import re

lib = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
widgets = unreal.get_editor_subsystem(unreal.WidgetBlueprintEditorSubsystem)
asset = ARGS["asset"]


def tag(of, key, value=None):
    if value is None:
        return str(lib.get_metadata_tag(of, key) or "")
    lib.set_metadata_tag(of, key, value)


def plain(name):
    return re.sub(r"[^a-z0-9]", "", re.sub(r"^(f|font)_", "", name.lower()))


def fonts(families):
    """{family: {path, faces}} of the game's own Font assets: the one called as the family is."""
    found = {}
    for d in assets_under("/Game"):
        if class_name(d) == "Font":
            found[plain(str(d.asset_name))] = "%s.%s" % (d.package_name, d.asset_name)
    out = {}
    for family in families:
        path = found.get(plain(family))
        if path:
            faces = []
            try:
                typeface = unreal.load_asset(path).get_editor_property("composite_font").get_editor_property("default_typeface")
                faces = [str(f.get_editor_property("name")) for f in typeface.get_editor_property("fonts")]
            except Exception:
                pass
            out[family] = {"path": path, "faces": faces}
    return out


def bring(pictures, folder):
    """Each picture as a texture for the interface: whole, sharp, and never streamed away."""
    out = {}
    for one in pictures:
        name = os.path.splitext(os.path.basename(one["file"]))[0]
        there = "%s/%s.%s" % (folder, name, name)
        # Twelve arrows are one texture.
        if there in out.values():
            out[one["name"]] = there
            continue
        task = unreal.AssetImportTask()
        for key, value in dict(filename=one["file"], destination_path=folder, destination_name=name, automated=True, replace_existing=True, save=False).items():
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
        texture = load("%s/%s" % (folder, name), "texture")
        for key, value in dict(lod_group=unreal.TextureGroup.TEXTUREGROUP_UI, mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                               compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON, srgb=True).items():
            texture.set_editor_property(key, value)
        save_asset(texture)
        out[one["name"]] = there
    return out


if ARGS["action"] == "look":
    had = mine = None
    if asset_exists(asset):
        old = load(asset, "Widget Blueprint")
        if not isinstance(old, unreal.WidgetBlueprint):
            raise RuntimeError("%s is there already and is a %s; give another name" % (asset, old.get_class().get_name()))
        made = tag(old, "RelayWidgets")
        if not made and not ARGS.get("replace"):
            raise RuntimeError("%s is there already and was not made from a Relay design. Nothing was changed. Ask the person before you put the design in it (replace: true), or give another name" % asset)
        mine = made.split()
        had = []
        for info in widgets.get_widgets(old):
            w, parent = info.get_editor_property("widget"), info.get_editor_property("parent")
            had.append([w.get_name(), w.get_class().get_name(), parent.get_name() if parent else ""])
    elif ARGS["class"] != "/Script/UMG.UserWidget" and unreal.load_class(None, ARGS["class"]) is None:
        raise RuntimeError("there is no class %s: written /Script/<Module>.<Class without the U>, and built" % ARGS["class"])
    emit({"widgets": had, "mine": mine or [], "fonts": fonts(ARGS["families"]), "pictures": bring(ARGS["pictures"], ARGS["textures"])})
elif ARGS["action"] == "finish":
    made = load(asset, "Widget Blueprint")
    tag(made, "RelayWidgets", " ".join(ARGS["mine"]))
    tag(made, "RelayFrom", ARGS["from"])
    out = {"saved": save_asset(made)}
    try:
        errors = [str(r.get_editor_property("property_name")) for r in widgets.get_bind_widget_requirements(made)
                  if not r.get_editor_property("is_optional") and not r.get_editor_property("is_bound")]
        if errors:
            out["errors"] = "the parent class wants widgets the design has not: %s. Give those layers these ids" % ", ".join(errors)
    except Exception:
        pass
    if ARGS["styles"]:
        try:
            path = ARGS["table"]
            if asset_exists(path):
                table = load(path, "Data Table")
            else:
                factory = unreal.DataTableFactory()
                factory.set_editor_property("struct", unreal.RichTextStyleRow.static_struct())
                table = tools.create_asset(path.rsplit("/", 1)[1], path.rsplit("/", 1)[0], unreal.DataTable, factory)
            if unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(ARGS["styles"])) and save_asset(table):
                out["table"] = path
        except Exception as e:
            out["errors"] = (out.get("errors", "") + " the table of text styles was not made: %s" % e).strip()
    try:
        widgets.export_widget_preview_to_png(made, ARGS["picture"])
    except Exception as e:
        out["no_picture"] = str(e)
    emit(out)
else:
    raise RuntimeError("unknown action %r" % ARGS["action"])
