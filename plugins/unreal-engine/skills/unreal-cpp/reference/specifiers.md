# Specifiers and meta keys

Lists taken from the 5.9 UHT and `CoreUObject/Public/UObject/ObjectMacros.h` [source].

A misspelled **specifier** stops the build. A misspelled **meta key** does nothing and says nothing: grep `ObjectMacros.h` (`namespace UM`) or the editor source for it.

## UPROPERTY

Pick at most one, two are an error:

| Specifier | On the Blueprint class | On placed actors |
|---|---|---|
| `EditAnywhere` | Edit | Edit |
| `EditDefaultsOnly` | Edit | Hidden |
| `EditInstanceOnly` | Hidden | Edit |
| `VisibleAnywhere` | Read | Read |
| `VisibleDefaultsOnly` | Read | Hidden |
| `VisibleInstanceOnly` | Hidden | Read |

Component pointers are `VisibleAnywhere`: the component's own values stay editable. `EditAnywhere` lets someone set the pointer to None.

| Blueprint | Effect |
|---|---|
| `BlueprintReadOnly`, `BlueprintReadWrite` | Get, or Get and Set |
| `BlueprintAssignable`, `BlueprintCallable`, `BlueprintAuthorityOnly` | For dynamic multicast delegates: bind, call, only with authority |
| `BlueprintGetter = Func`, `BlueprintSetter = Func` | Go through a `UFUNCTION` |
| `Getter`, `Setter`, `FieldNotify` | Native accessors, and change messages for MVVM |

| Saving, config, network | Effect |
|---|---|
| `Transient` | Not saved |
| `DuplicateTransient`, `NonPIEDuplicateTransient` | Reset on duplicate, the second not for PIE. `NonPIETransient` is the deprecated name |
| `TextExportTransient` | Not in copy and paste |
| `SkipSerialization` | Not in binary saves, still in text |
| `SaveGame` | Written by archives with `ArIsSaveGame` |
| `Config`, `GlobalConfig` | From the class's ini. Needs `UCLASS(Config = ...)`, not for object pointers |
| `Replicated`, `ReplicatedUsing = OnRep_X` | Register in `GetLifetimeReplicatedProps` |
| `NotReplicated` | Only for struct members |
| `Instanced` | Owns the object, edited in place. The class needs `EditInlineNew`. Replaces `EditInline` |
| `Export`, `NoClear`, `NonTransactional` | Export the object with it, forbid None, leave out of undo |

| Details panel | Effect |
|---|---|
| `Category = "A\|B"` | Category and subcategory |
| `AdvancedDisplay`, `SimpleDisplay` | Folded, always shown |
| `EditFixedSize` | Array length can't be changed |
| `Interp` | Sequencer can animate it |
| `AssetRegistrySearchable` | Searchable without loading the asset |

No longer valid: `Localized`, `RepRetry`, `EditInline` (errors).

### Meta keys for properties

| Meta | Effect |
|---|---|
| `ClampMin`, `ClampMax`, `UIMin`, `UIMax` | Limits in the editor only, not in code. `UI...` is just the slider |
| `Units = "cm"`, `ForceUnits = "cm"` | Show the unit, the second without converting |
| `EditCondition = "bUseX"` or `"Mode == EMode::A"`, `EditConditionHides`, `InlineEditConditionToggle` | Edit, hide, or tick box depending on another value |
| `AllowPrivateAccess = "true"` | Blueprint access to a private member |
| `ExposeOnSpawn = "true"` | Pin on spawn nodes. Needs Blueprint access |
| `MakeEditWidget = "true"` | Handle in the viewport for a vector or transform |
| `AllowedClasses`, `DisallowedClasses` (`"/Script/Engine.StaticMesh"`) | Filter the asset picker |
| `MetaClass = "/Script/Engine.Actor"`, `MustImplement = "/Script/MyGame.Interactable"` | Filter the class picker |
| `RowType = "/Script/MyGame.WeaponRow"` | For `FDataTableRowHandle` |
| `GetOptions = "FuncName"` | Dropdown for `FString` and `FName`. Also a static `"Module.Class.Function"` |
| `TitleProperty = "DisplayName"` | Headline of array entries |
| `Bitmask`, `BitmaskEnum = "/Script/MyGame.EDamageFlags"` | Integer as flags |
| `Categories = "Tag.Parent"` | Filter gameplay tags |
| `ShowOnlyInnerProperties`, `NoResetToDefault`, `MultiLine = "true"`, `ForceInlineRow` | Layout |
| `BindWidget`, `BindWidgetOptional`, `BindWidgetAnim` | UMG, see `unreal-ui` |
| `DisplayName`, `DeprecatedProperty`, `DeprecationMessage` | Names and warnings. The comment above the member is the tooltip |
| `PythonReadWrite`, `PythonReadOnly` | Python sees it without Blueprint access |

## UFUNCTION

| Specifier | Effect |
|---|---|
| `BlueprintCallable` | Node with exec pins |
| `BlueprintPure` | No exec pins, runs again for every pin that reads it. `BlueprintPure = false` gives a const function exec pins. Needs an output |
| `BlueprintImplementableEvent` | Blueprint writes the body. Can't be private |
| `BlueprintNativeEvent` | C++ body in `Name_Implementation`. The function itself is not virtual |
| `BlueprintAuthorityOnly`, `BlueprintCosmetic` | Only with authority, not on dedicated servers |
| `CallInEditor` | Button in the Details panel |
| `Exec` | Console command, on PlayerController, its Pawn, HUD, GameMode, GameInstance, CheatManager |
| `Server`, `Client`, `NetMulticast` with `Reliable` or `Unreliable` | RPC, one of the two is required. Body in `Name_Implementation`. Strings and arrays go by const reference |
| `WithValidation` | Adds `bool Name_Validate(...)`. False disconnects the caller |
| `SealedEvent`, `FieldNotify`, `CustomThunk` | Can't be overridden, change messages, own glue code |

Reference parameters that aren't const become **output** pins, unless `UPARAM(ref)`. `UPARAM(DisplayName = "X")` renames a pin.

| Meta | Effect |
|---|---|
| `WorldContext = "WorldContextObject"` | Filled in by Blueprint, for static functions |
| `DefaultToSelf = "Target"`, `HidePin = "Param"` | Default and hide a pin |
| `AutoCreateRefTerm = "Param"` | A const-ref pin may stay empty |
| `AdvancedDisplay = "A,B"` or `"2"` | Fold pins |
| `ExpandEnumAsExecs = "Result"`, `ExpandBoolAsExecs = "ReturnValue"` | One exec pin per value |
| `DeterminesOutputType = "Class"`, `DynamicOutputParam = "OutActors"` | Output type follows a class pin |
| `Latent`, `LatentInfo = "LatentInfo"` | Latent node with an `FLatentActionInfo` parameter |
| `DisplayName`, `Keywords`, `CompactNodeTitle`, `ReturnDisplayName` | Looks and search |
| `DevelopmentOnly`, `BlueprintProtected`, `UnsafeDuringActorConstruction`, `CallableWithoutWorldContext` | Limits |
| `BlueprintInternalUseOnly = "true"` | Hidden from the palette |
| `DeprecatedFunction`, `DeprecationMessage` | Warn who uses it |
| `PythonCallable` | Python can call it, Blueprint can't see it |
| `AICallable`, `AIRuntimeCallable`, `AIAccessMode = "Read"` or `"Write"` | On static functions of a `UToolsetDefinition` subclass: a tool of your own for agents, next to Epic's (module `ToolsetRegistry`, experimental) |

## UCLASS

| Specifier | Effect |
|---|---|
| `Blueprintable`, `BlueprintType` (and `Not...`) | Can be a Blueprint parent, can be a variable type |
| `Abstract` | Can't be created or placed |
| `Config = Game`, `DefaultConfig`, `GlobalUserConfig`, `ProjectUserConfig` | Which ini, and whether it saves to the project's `Default*.ini` |
| `MinimalAPI` | Exports only what `Cast` needs. Other functions need `MYGAME_API` one by one |
| `EditInlineNew`, `DefaultToInstanced` | For objects edited in place |
| `Within = OuterClass` | The outer has to be of this class |
| `Transient`, `Const`, `Placeable`, `NotPlaceable` | As they say |
| `HideCategories`, `ShowCategories`, `PrioritizeCategories`, `AutoExpandCategories`, `CollapseCategories` | Details panel |
| `HideDropdown`, `ClassGroup = (Name)` | Pickers, Add Component menu |
| `Deprecated` | The name becomes `UDEPRECATED_Name` |

Meta: `BlueprintSpawnableComponent` (shows up in Add Component), `DisplayName`, `ShortTooltip`, `IsBlueprintBase`, `ChildCanTick`, `ChildCannotTick`.

`DependsOn` is an error now: include the header instead.

## USTRUCT

`BlueprintType` (required for Blueprint), `Atomic`, `NoExport`, `HasDefaults`. Meta: `HasNativeMake`, `HasNativeBreak`, `DisableSplitPin`. No `UFUNCTION`s in structs, use a `UBlueprintFunctionLibrary`. Rows of a Data Table derive from `FTableRowBase`.

## UENUM

```cpp
UENUM(BlueprintType)
enum class EWeaponType : uint8                 // Blueprint takes uint8 only
{
    None     UMETA(Hidden),
    Rifle    UMETA(DisplayName = "Assault Rifle"),
    Shotgun
};

UENUM(BlueprintType, meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class EDamageFlags : uint8
{
    None   = 0 UMETA(Hidden),
    Fire   = 1 << 0,
    Poison = 1 << 1
};
ENUM_CLASS_FLAGS(EDamageFlags);

UPROPERTY(EditAnywhere, Category = "Damage", meta = (Bitmask, BitmaskEnum = "/Script/MyGame.EDamageFlags"))
uint8 DamageFlags = 0;
```
- Give every enum an entry with value 0. UHT warns otherwise, and new memory is zero.
- `UEnum::GetValueAsString(Value)` gives `EWeaponType::Rifle`, `UEnum::GetDisplayValueAsText(Value)` the display name (not for saving or comparing).

## UINTERFACE

`UINTERFACE(MinimalAPI, Blueprintable)`, or `meta = (CannotImplementInterfaceInBlueprint)` for C++ only. Functions stand on the `I` class. Callable functions of a Blueprint interface have to be events. No `BlueprintPure`.

## Types a UPROPERTY takes

Yes: `bool`, `uint8 bFlag : 1`, all integer sizes, `float`, `double`, `FString`, `FName`, `FText`, `UENUM`s, `USTRUCT`s, `TObjectPtr`, `TSubclassOf`, `TSoftObjectPtr`, `TSoftClassPtr`, `TWeakObjectPtr`, `TScriptInterface`, `TArray`, `TMap`, `TSet` (one level), `TOptional` (for Blueprint if its value type is), dynamic delegates.

In Blueprint only `uint8`, `int32`, `int64`, `float`, `double` of the numbers.

No: `TSharedPtr`, `TUniquePtr`, `std::` types, plain pointers to non-UObjects, containers in containers.
