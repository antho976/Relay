# Balance in data: tables, imports, checks, formulas, logs of play

Read this before you put a tunable number anywhere, import a table, build a price or level curve, or add telemetry. The C++ and the Python were checked against the 5.9 source and not run.

## 1. Where a number lives
| What | As | Why |
|---|---|---|
| A kind of thing: weapon, enemy, item | `UPrimaryDataAsset`, one asset each | Typed, may point to mesh and sounds, found by the Asset Manager |
| Many rows of the same shape: loot, prices, lines | `UDataTable` with a row struct | Goes out and in as CSV or JSON, so a change can be read in git |
| Numbers that grow with level, distance, time | `UCurveTable` row or `UCurveFloat` | `Eval(X)` between the points |
| Names, states, flags | Gameplay Tags | `Status.Burning` also answers to `Status` |
| A few values for the whole game | `UDeveloperSettings` | Lands as text in `Config/DefaultGame.ini` |
| Abilities and attributes | Effects with curve tables | `unreal-gas` |

Rules:
- No tunable number as a literal in a function or a graph. While you still search for the fun, one struct with defaults in one header is enough. Move it into assets as soon as a person wants to turn it.
- Each number exists **once**. If a sheet is the source, nobody changes the asset.
- Definitions point to meshes, sounds and effects with `TSoftObjectPtr`. Hard pointers load the whole game with the first weapon.

```cpp
UCLASS(BlueprintType)
class UWeaponDefinition : public UPrimaryDataAsset                       // Engine/DataAsset.h
{
	GENERATED_BODY()
public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1"))    float Damage = 50.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0.05")) float Interval = 0.35f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") FCurveTableRowHandle DamageByDistance;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") FGameplayTagContainer Tags;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") TSoftObjectPtr<UStaticMesh> Mesh;
	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("Weapon"), GetFName()); }
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;        // Misc/DataValidation.h
#endif
};
```
The Asset Manager has to know the type, or a packaged game lacks it:
```ini
; DefaultGame.ini
[/Script/Engine.AssetManagerSettings]
+PrimaryAssetTypesToScan=(PrimaryAssetType="Weapon",AssetBaseClass=/Script/MyGame.WeaponDefinition,bHasBlueprintClasses=False,bIsEditorOnly=False,Directories=((Path="/Game/Data/Weapons")),Rules=(CookRule=AlwaysCook))
```
Tags: `Config/DefaultGameplayTags.ini`, or `GameplayTagsToolset` (`AddTag`, `ListTags`, `FindReferencersByTag`, `RenameTag`), or in C++ with `UE_DECLARE_GAMEPLAY_TAG_EXTERN` and `UE_DEFINE_GAMEPLAY_TAG_COMMENT` (`NativeGameplayTags.h`), where a typing mistake becomes a compile error.

## 2. Changing one value
- Whole tables: `ue_assets export/import` writes a table out as CSV or JSON and reads it back.
- Single rows, with the engine's `EditorToolset.DataTableToolset`: `GetSchema`, `ListRows`, `GetRows`, `SetRows` with `{"Pistol": {"Damage": 50}}` (only what you name changes). `CurveTableToolset`: `ImportFile`, `SetKeys`, `GetKeys`. `DataAssetToolset.Create`, then `ObjectToolset.SetProperties`.
- One property: `ObjectToolset.SetProperties` through `ue_toolset`. Or:
```python
import unreal
with unreal.ScopedEditorTransaction("pistol damage"):
    a = unreal.EditorAssetLibrary.load_asset("/Game/Data/Weapons/DA_Pistol")
    a.set_editor_property("damage", 50.0)        # C++ Damage; bCanFire would be can_fire
    unreal.EditorAssetLibrary.save_loaded_asset(a)
a.get_editor_property("damage")
```
Say afterwards which assets you changed. Not while the game plays in the editor.

## 3. A sheet as source
```cpp
USTRUCT(BlueprintType)
struct FWeaponRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Damage = 50.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Price = 100;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTagContainer Tags;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<UStaticMesh> Mesh;
};
```
```csv
---,DisplayName,Damage,Price,Tags,Mesh
Pistol,"Service Pistol",50,150,"(GameplayTags=((TagName=""Weapon.Pistol"")))",/Game/Weapons/SM_Pistol.SM_Pistol
```
The first column is the row's name. Headers are the **C++** names. Structs are written in Unreal's own text form, quotes doubled.

A curve table: first line the X values, then one curve a line.
```csv
Name,0,500,1500,3000
Pistol.DamageByDistance,1,1,0.8,0.5
Shotgun.DamageByDistance,1,0.7,0.25,0
```

Reading both in:
```python
import unreal

def read_csv(file, folder, name, row_struct=None):
    t = unreal.AssetImportTask()
    for k, v in dict(filename=file, destination_path=folder, destination_name=name, replace_existing=True, automated=True, save=True).items():
        t.set_editor_property(k, v)
    f = unreal.CSVImportFactory()
    s = f.get_editor_property("automated_import_settings")
    if row_struct:
        s.set_editor_property("import_row_struct", unreal.load_object(None, row_struct))     # "/Script/MyGame.WeaponRow", without F
    else:
        s.set_editor_property("import_type", unreal.CSVImportType.ECSV_CURVE_TABLE)
        s.set_editor_property("import_curve_interp_mode", unreal.RichCurveInterpMode.RCIM_LINEAR)   # RCIM_CONSTANT for steps
    f.set_editor_property("automated_import_settings", s)
    t.set_editor_property("factory", f)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    return [str(p) for p in t.get_editor_property("imported_object_paths")]

root = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "Data/"
read_csv(root + "Weapons.csv", "/Game/Data", "DT_Weapons", "/Script/MyGame.WeaponRow") + read_csv(root + "WeaponCurves.csv", "/Game/Data", "CT_Weapons")
```
- Keep the CSV **outside** `Content/`, or the editor may offer to import it by itself.
- An existing table: `unreal.DataTableFunctionLibrary.fill_data_table_from_csv_file(table, path)`, then save. Read back: `get_data_table_row_names`, `get_data_table_column_as_string(table, "Damage")`.
- In C++: `FDataTableRowHandle::GetRow<FWeaponRow>(TEXT("why"))`, or `Table->FindRow<FWeaponRow>(Name, TEXT("why"))`. Curves: `Handle.Eval(X, TEXT("why"))`.
- Text a player reads needs a string table, not a plain cell (`unreal-narrative`).

## 4. Let the data be checked
```cpp
#if WITH_EDITOR
EDataValidationResult UWeaponDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult R = Super::IsDataValid(Context);
	const float Rest = FMath::Fmod(100.f, Damage);
	if (Rest > 0.f && Rest < 0.25f * Damage) Context.AddWarning(INVTEXT("The last shot is mostly wasted: a little more damage saves a whole round"));
	if (Interval <= 0.f) { Context.AddError(INVTEXT("Interval must be above 0")); R = EDataValidationResult::Invalid; }
	return R;
}
#endif
```
It runs when the asset is saved, and for all with the commandlet `-run=DataValidation` or a right click, Validate Assets.

Before the import, with plain Python: X values rise; health and damage never fall with the level; no row without a price; every enemy health against every weapon's damage, printed as shots to kill. That one table finds more than an hour of play.

## 5. Formulas
Each one in exactly one function, the constants in data.

| | |
|---|---|
| Shots to kill | `ceil(Health / Damage)`. The only number the player feels. See rule 1 in `SKILL.md` |
| Time to kill | `(Shots - 1) * Interval`, plus reloading. Bands: `pacing-and-supplies.md` 6 |
| Damage a second | `Damage * Shots a second * Hit rate * (1 + CritChance * (CritFactor - 1))`. Take the hit rate from logs, not 1 |
| Armour | `Damage * K / (K + Armour)`: never reaches 0. K is the armour that halves the damage |
| Points for the next level | `A * n^k`, k 1.5 to 2.5, calm. `A * g^(n-1)`, g 1.08 to 1.2, becomes a wall. Plot **minutes for each level**, not points [judgement] |
| Price | hours it should cost, times what he earns an hour at that point |
| Loot | weights, not per cent. A guarantee after N misses for what he needs to go on |

**Supplies and money**: list every source and every sink with its amount for each area or hour. What stays in the pocket at the end is what you balance. A currency with nothing left to buy has no meaning. A worked list for ammunition is in `pacing-and-supplies.md` 2.

## 6. The way of working
1. Write down what you want first: shots, seconds, minutes, rounds left.
2. Work out the numbers from that. Fights: `scripts/fight_sim.py`.
3. Robots for what it costs, the person for how it feels.
4. Compare wanted and found. Change **one** number, by enough to notice: a fifth at least. [judgement]
5. Same robot, same starts, before and after. Write both into the decision.
6. A thing that everybody uses or nobody uses is wrong, whatever its numbers say.

## 7. Play written down as data
One line of JSON for each event, a file for each session. `Build.cs`: `"Json"`. Includes: `Serialization/JsonSerializer.h`, `Policies/CondensedJsonPrintPolicy.h`.
```cpp
void UPlayRecord::Initialize(FSubsystemCollectionBase& C)                 // a UGameInstanceSubsystem
{
	Super::Initialize(C);
	File = FPaths::ProjectSavedDir() / TEXT("PlayRecords") / FGuid::NewGuid().ToString() + TEXT(".jsonl");
}
void UPlayRecord::Event(const FString& What, const FVector& Where, const TMap<FString, FString>& More)
{
	const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
	O->SetStringField(TEXT("event"), What);
	O->SetNumberField(TEXT("t"), GetWorld() ? GetWorld()->GetTimeSeconds() : 0.);
	O->SetNumberField(TEXT("x"), Where.X); O->SetNumberField(TEXT("y"), Where.Y); O->SetNumberField(TEXT("z"), Where.Z);
	for (const auto& P : More) O->SetStringField(P.Key, P.Value);
	FString Line;
	FJsonSerializer::Serialize(O, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Line));
	FFileHelper::SaveStringToFile(Line + LINE_TERMINATOR, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
}
```
Events: start and end of an area with its time, death with killer and the last three strikes, checkpoint with health and rounds, taken, used, setting changed, stopped playing and where. What to log in a fight: `testing-without-hands.md` 4.

- Deaths as dots on a picture of the map from above show the bad corner at once.
- Compare: time for each area, deaths, rounds left at the checkpoints, what is used how often.
- For a game that is sold: ask the player, send nothing that names him, and read the rules of the platform. The engine's interface is `IAnalyticsProvider`.

## 8. With several testers
One question, a **packaged** build, no word from you while they play. Write down where they stop, die, get lost. Ask "what annoyed you most?", not "did you like it?". One person is an opinion, the same thing from three is a finding. How to ask a single person: `testing-without-hands.md` 5.
