"""The table filled from its CSV, as the task's real answer does it in the editor."""
import os
import unreal

table = unreal.load_asset("/Game/Bench/DT_Enemies")
with open(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Data/Enemies.csv")) as f:
    if not unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(table, f.read()):
        raise RuntimeError("the table was not filled")
if not unreal.EditorAssetLibrary.save_loaded_asset(table, only_if_is_dirty=False):
    raise RuntimeError("the table was not saved")
print("BENCH_MADE")
