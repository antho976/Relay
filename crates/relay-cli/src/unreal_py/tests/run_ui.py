# Runs import_ui.py against a small stand-in for the editor: what is there is read or refused, the game's
# font is found, pictures become textures for an interface. Usage: python3 run_ui.py
import contextlib, io, json, os, sys, types

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.dirname(HERE)
world, pictured = {}, []


class Thing(object):
    def __init__(self, **have):
        self.__dict__.update(have)

    def get_editor_property(self, key):
        return self.__dict__[key]

    def set_editor_property(self, key, value):
        self.__dict__[key] = value


class Asset(Thing):
    def __init__(self, **have):
        super().__init__(tags={}, **have)

    def get_class(self):
        return Thing(get_name=lambda: type(self).__name__)

    def get_name(self):
        return self.name


class WidgetBlueprint(Asset):
    pass


class DataTable(Asset):
    pass


class Font(Asset):
    pass


def widget(kind, name, parent=None):
    return Thing(widget=type(kind, (Asset,), {})(name=name), parent=parent and Asset(name=parent))


def bring(tasks):
    world[tasks[0].destination_path + "/" + tasks[0].destination_name] = Asset()


def table(name, folder, kind, factory):
    world[folder + "/" + name] = DataTable(struct=factory.struct)
    return world[folder + "/" + name]


def fill(of, text):
    of.rows = json.loads(text)
    return True


fake = types.ModuleType("unreal")
fake.__dict__.update(
    WidgetBlueprint=WidgetBlueprint, DataTable=DataTable, WidgetBlueprintEditorSubsystem="widgets", AssetImportTask=Thing, DataTableFactory=Thing,
    RichTextStyleRow=Thing(static_struct=lambda: "row"), DataTableFunctionLibrary=Thing(fill_data_table_from_json_string=fill),
    TextureGroup=Thing(TEXTUREGROUP_UI="ui"), TextureMipGenSettings=Thing(TMGS_NO_MIPMAPS="none"), TextureCompressionSettings=Thing(TC_EDITOR_ICON="icon"),
    load_asset=lambda path: world.get(path.split(".")[0]), load_class=lambda outer, path: None,
    get_editor_subsystem=lambda which: Thing(get_widgets=lambda w: w.widgets, get_bind_widget_requirements=lambda w: [Thing(property_name="Ammo", is_optional=False, is_bound=False)],
                                             export_widget_preview_to_png=lambda w, path: pictured.append(path)),
    AssetRegistryHelpers=Thing(get_asset_registry=lambda: Thing(
        is_loading_assets=lambda: False, get_assets_by_package_name=lambda path: [1] if path in world else [],
        get_assets_by_path=lambda root, recursive=True: [Thing(package_name=path, asset_name=path.rsplit("/", 1)[1], asset_class_path=Thing(asset_name=type(a).__name__)) for path, a in world.items()])),
    AssetToolsHelpers=Thing(get_asset_tools=lambda: Thing(import_asset_tasks=bring, create_asset=table)),
    EditorAssetLibrary=Thing(get_metadata_tag=lambda a, key: a.tags.get(key, ""), set_metadata_tag=lambda a, key, value: a.tags.__setitem__(key, value), save_loaded_asset=lambda a, dirty: True),
)
sys.modules["unreal"] = fake


def run(action, **more):
    args = dict({"action": action, "asset": "/Game/UI/WBP_Title", "from": "relay:design/1/title", "class": "/Script/UMG.UserWidget", "replace": None}, **more)
    code = "ARGS_JSON = %r\n%s\n%s" % (json.dumps(args), open(os.path.join(SRC, "common.py")).read(), open(os.path.join(SRC, "import_ui.py")).read())
    out = io.StringIO()
    try:
        with contextlib.redirect_stdout(out):
            exec(compile(code, "import_ui.py", "exec"), {})
    except RuntimeError as error:
        return str(error)
    return json.loads([l for l in out.getvalue().splitlines() if l.startswith("RELAY_JSON:")][-1][len("RELAY_JSON:"):])


def check(cond, what):
    if not cond:
        print("FAIL:", what)
        sys.exit(1)


look = dict(families=["Geist", "Sora"], pictures=[{"name": "Mark", "file": "/tmp/T_Title_Mark.png"}, {"name": "Mark2", "file": "/tmp/T_Title_Mark.png"}], textures="/Game/UI/Textures")
world["/Game/UI/F_Geist"] = Font(composite_font=Thing(default_typeface=Thing(fonts=[Thing(name="Regular"), Thing(name="Bold")])))
said = run("look", **look)
check(said["widgets"] is None and said["fonts"] == {"Geist": {"path": "/Game/UI/F_Geist.F_Geist", "faces": ["Regular", "Bold"]}}, said)
check(said["pictures"] == dict.fromkeys(["Mark", "Mark2"], "/Game/UI/Textures/T_Title_Mark.T_Title_Mark") and world["/Game/UI/Textures/T_Title_Mark"].lod_group == "ui", said)
check("no class /Script/Game.Menu" in run("look", **dict(look, **{"class": "/Script/Game.Menu"})), "a parent class that is not there")

# One somebody made is not taken; one of Relay's is read, with what was added to it.
made = world["/Game/UI/WBP_Title"] = WidgetBlueprint(widgets=[widget("CanvasPanel", "Root"), widget("TextBlock", "Credits", "Root")])
check("was not made from a Relay design" in run("look", **look), "somebody's own")
done = run("finish", mine=["Root", "Title"], picture="/tmp/x.png", table="/Game/UI/DT_TitleText", styles=[{"Name": "h1"}])
check(done["saved"] and done["table"] == "/Game/UI/DT_TitleText" and world[done["table"]].rows == [{"Name": "h1"}] and "Ammo" in done["errors"] and pictured, done)
said = run("look", **look)
check(said["mine"] == ["Root", "Title"] and said["widgets"] == [["Root", "CanvasPanel", ""], ["Credits", "TextBlock", "Root"]], said)
print("ok")
