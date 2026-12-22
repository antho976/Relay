"""BP_Lever, as the task's real answer makes it in the editor."""
import unreal

factory = unreal.BlueprintFactory()
factory.set_editor_property("parent_class", unreal.Lever)
made = unreal.AssetToolsHelpers.get_asset_tools().create_asset("BP_Lever", "/Game/Bench", unreal.Blueprint, factory)
parts = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
root = parts.k2_gather_subobject_data_for_blueprint(made)[0]
handle, why = parts.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=root, new_class=unreal.PointLightComponent, blueprint_context=made))
if str(why):
    raise RuntimeError("the light was not added: %s" % why)
parts.rename_subobject(handle, unreal.Text("Glow"))
light = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(handle))
light.set_editor_property("intensity", 800.0)
unreal.BlueprintEditorLibrary.compile_blueprint(made)
unreal.get_default_object(made.generated_class()).set_editor_property("pulls_needed", 3)
if not unreal.EditorAssetLibrary.save_loaded_asset(made, only_if_is_dirty=False):
    raise RuntimeError("the Blueprint was not saved")
print("BENCH_MADE")
