"""Run in the editor by `unreal.py setup`: the fixture's binary assets, made from its text."""
import os
import unreal

tools, lib = unreal.AssetToolsHelpers.get_asset_tools(), unreal.EditorAssetLibrary
root = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())

factory = unreal.DataTableFactory()
factory.set_editor_property("struct", unreal.EnemyRow.static_struct())
table = tools.create_asset("DT_Enemies", "/Game/Bench", unreal.DataTable, factory)
with open(os.path.join(root, "Data/Enemies.csv")) as f:
    if not unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(table, f.read()):
        raise RuntimeError("the table was not filled")
if not lib.save_loaded_asset(table, only_if_is_dirty=False):
    raise RuntimeError("the table was not saved")

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if not levels.new_level("/Game/Bench/L_Arena"):
    raise RuntimeError("the map was not made")
floor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -50))
floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
floor.set_actor_scale3d(unreal.Vector(40, 40, 1))
floor.set_actor_label("Floor")
actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 100))
actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), unreal.Rotator(pitch=-50, yaw=30, roll=0))
actors.spawn_actor_from_class(unreal.DoorActor, unreal.Vector(400, 0, 0)).set_actor_label("Door")
if not levels.save_current_level():
    raise RuntimeError("the map was not saved")
print("BENCH_MADE")
