# Building Widget Blueprints from Python and toolsets

An agent can do the whole job: create the asset, build the tree, set properties and slots, bind events, animate, compile and check. The route is `UWidgetBlueprintEditorSubsystem` in the `UMGEditor` module. It is open to Python and to the engine's toolsets [source, `WidgetBlueprintEditorSubsystem.h`]. Editor only. The Python examples need the Python plugin and Editor Scripting Utilities, both off by default [source].

## Find what exists

```python
import unreal
ar = unreal.AssetRegistryHelpers.get_asset_registry()
flt = unreal.ARFilter(
    class_paths=[unreal.TopLevelAssetPath("/Script/UMGEditor", "WidgetBlueprint")],
    package_paths=["/Game/UI"], recursive_paths=True)
for ad in ar.get_assets(flt):
    unreal.log(f"{ad.package_name} {ad.get_tag_value('ParentClass')}")
```

## Create the asset

Two ways, with the same result, because the factory calls the subsystem [source, `WidgetBlueprintFactory.cpp`].

```python
import unreal
sub = unreal.get_editor_subsystem(unreal.WidgetBlueprintEditorSubsystem)
parent = unreal.load_class(None, "/Script/MyGame.HealthBarWidget")   # /Script/<Module>.<Class without the U>

# A. The subsystem. Raises a script error and returns None when the asset exists or the path is bad
wbp = sub.create_widget_blueprint("/Game/UI/HUD", "WBP_HealthBar", parent)
```

```python
# B. The normal asset route, the same as for any other asset type
factory = unreal.WidgetBlueprintFactory()
factory.set_editor_property("parent_class", parent)
tools = unreal.AssetToolsHelpers.get_asset_tools()
wbp = tools.create_asset("WBP_HealthBar", "/Game/UI/HUD", unreal.WidgetBlueprint, factory)
```

Check `parent` first. With a bad parent class the factory opens a message box, and that blocks an unattended editor [source].

Route B may put a root panel in the tree, from the project's Default Root Widget setting [source]. Call `get_widgets` before you add your own root.

## Build the tree

```python
root = sub.create_and_add_widget(wbp, unreal.Overlay, "Root")                     # no parent = the root
bar  = sub.create_and_add_widget(wbp, unreal.ProgressBar, "HealthBar", root.widget)
text = sub.create_and_add_widget(wbp, unreal.TextBlock, "HealthText", root.widget)

bar.slot.set_editor_property("horizontal_alignment", unreal.HorizontalAlignment.H_ALIGN_FILL)
bar.slot.set_editor_property("vertical_alignment", unreal.VerticalAlignment.V_ALIGN_FILL)

if not sub.compile_widget_blueprint(wbp):
    unreal.log_error("WBP_HealthBar does not compile, read the log")
unreal.EditorAssetLibrary.save_loaded_asset(wbp)
```

- `CreateAndAddWidget(WidgetBlueprint, WidgetClass, WidgetDisplayName, ParentWidget = nullptr, ChildIndex = -1)`. It returns an `FUMGWidgetInfo` with `Widget`, `Parent`, `Slot`, `NamedSlotHost`, `WidgetClassPath`, `WidgetName`, `bIsVariable`, `bInherited` and `UIComponents` [source].
- Layout (padding, alignment, anchors) lives on the **slot**, not on the widget. The slot class depends on the parent panel.
- Do not guess property names. Through the toolsets, list them with `ObjectTools.list_properties` first [source, `umg_basics.py`].
- A C++ `BindWidget` field is matched by name and class. **Is Variable** does not need to be on for it [source, `WidgetBlueprintCompiler.cpp`]. Turn it on for widgets that only the Blueprint graph uses.

## Everything the subsystem does

| Job | Functions |
|---|---|
| Create and fill | `CreateWidgetBlueprint`, `CreateAndAddWidget`, `SetNamedSlotContent`, `AddUIComponent`, `RemoveUIComponent`, `MoveUIComponent` |
| Change the tree | `RenameWidget`, `MoveWidget`, `RemoveWidget`, `WrapWidgets`, `ToggleWidgetAsVariable`, `ReplaceWidgetWithTemplate`, `ReplaceWidgetWithNamedSlot`, `ReplaceWidgetWithChild` |
| Events | `BindToEventProperty` |
| Read | `GetWidgets`, `GetNamedSlots`, `GetBindWidgetRequirements`, `ListWidgetBlueprints`, `ListWidgetClasses`, `GetWidgetClassInfo`, `GetContainerWidgetNavigationDoc` |
| Palette | `GetPaletteFavorites`, `AddPaletteFavorite`, `RemovePaletteFavorite`, `GetPaletteCategory`, `SetPaletteCategory` |
| Compile and look | `CompileWidgetBlueprint`, `ExportWidgetPreviewToPNG`, `CaptureWidgetThumbnail` |
| Animations | `CreateWidgetAnimation`, `ListWidgetAnimations`, `FindWidgetAnimation`, `RenameWidgetAnimation`, `SetWidgetAnimationLength`, `SetWidgetAnimationDisplayLabel`, `DuplicateWidgetAnimation`, `MoveWidgetAnimation`, `RemoveWidgetAnimation` |
| Animation bindings | `AddWidgetToAnimation`, `GetWidgetAnimationBindings`, `GetWidgetAnimationBindingInfos`, `RemoveWidgetBinding`, `GetTransformMask2D`, `SetTransformMask2D`, `SetWidgetMaterialTrackBrushPropertyPath`, `GetWidgetMaterialTrackBrushPropertyPath` |

Things to know [source]:

- `GetBindWidgetRequirements` takes the **Widget Blueprint**, not the C++ class. Each entry says `PropertyName`, `RequiredClass`, `bIsAnimation`, `bIsOptional`, `bIsBound` and `bIsCorrectClass`.
- `BindToEventProperty(WidgetBlueprint, EventName, PropertyName, PropertyClass, bShouldJumpToNode = false)` **adds an event node to the Blueprint graph**. For logic in C++, bind the delegate in `NativeOnInitialized` instead.
- `CompileWidgetBlueprint` returns false when the compile fails, with the missing bindings in the error.
- `RenameWidget` updates the references and does not compile. Compile after it.
- `ExportWidgetPreviewToPNG` needs a compiled blueprint and an editor that renders. It fails with `-nullrhi` and in a commandlet.

## Reparent an existing blueprint

```python
wbp = unreal.load_asset("/Game/UI/HUD/WBP_HealthBar")
unreal.BlueprintEditorLibrary.reparent_blueprint(wbp, unreal.load_class(None, "/Script/MyGame.HealthBarWidget"))
missing = [r for r in sub.get_bind_widget_requirements(wbp)
           if not r.get_editor_property("is_optional") and not r.get_editor_property("is_bound")]
```

A new parent with new required bindings does not compile until the widgets exist. Add what `missing` lists, then compile.

## Put a widget class into a C++ property

Example: a `TSubclassOf<UUserWidget> HUDClass` on a player controller Blueprint.

```python
lib = unreal.EditorAssetLibrary
cdo = unreal.get_default_object(lib.load_blueprint_class("/Game/Core/BP_PlayerController"))
cdo.set_editor_property("hud_class", lib.load_blueprint_class("/Game/UI/HUD/WBP_HealthBar"))
lib.save_asset("/Game/Core/BP_PlayerController", only_if_is_dirty=False)
```

Style classes, controller data and the CommonUI input data are normal Blueprint classes. Create them with `unreal.BlueprintFactory` and its `parent_class`, and set their defaults the same way.

## Widget animations

The order that works [source, EditorToolset `widget_animation.py`]:

1. Compile the blueprint, then `CreateWidgetAnimation(WBP, "FadeIn", 0.25)`.
2. `AddWidgetToAnimation(WBP, Animation, Widget)` returns a binding. To animate padding or anchors, pass the widget's **slot**.
3. `MovieSceneBindingExtensions.AddTrack(Binding, TrackClass)`, then `MovieScenePropertyTrackExtensions.SetPropertyNameAndPath`.
4. `MovieSceneTrackExtensions.AddSection`, then `MovieSceneSectionExtensions.SetRange`.
5. `MovieSceneSectionExtensions.GetNumericChannels`, then `AddFloatKey`, or `AddDoubleKey` for a double channel.
6. Compile and save.

| Property | Track class | Name and path |
|---|---|---|
| Opacity | `MovieSceneFloatTrack` | `"RenderOpacity"`, `"RenderOpacity"` |
| Move, scale, rotate | `MovieScene2DTransformTrack` | `"Render Transform"`, `"RenderTransform"` |
| Colour | `MovieSceneColorTrack` | `"ColorAndOpacity"`, `"ColorAndOpacity"` |
| Padding (slot binding) | `MovieSceneMarginTrack` | `"Padding"`, `"Padding"` |

`add_possessable` does not work on a widget animation and returns an empty id. An animation may not share a name with a widget. Rename, remove, duplicate and move do not work during play.

Keys can be checked by reading them back. Whether the motion feels right cannot: film it in play and say that it was judged from frames.

## Before you call a screen done

1. `GetBindWidgetRequirements` shows every required entry bound, with the correct class.
2. `CompileWidgetBlueprint` returns true, and `ue_log` shows no `Error` or `Warning` for the asset.
3. `GetWidgets` shows the tree you meant.
4. `ExportWidgetPreviewToPNG` shows the layout. Anchors, safe zone and timing still need a capture in play.
5. Play, open the screen, capture it with `ue_screenshot`, and walk through it with a pad.

Binary assets cannot be merged. Save in small steps, and check who else edits the asset first.

## The click path, when no tool is available

Palette: search the widget, drag it onto the Hierarchy. Details, top field: rename it to the exact `BindWidget` name. Slot section: anchors, alignment, padding, size. Animations panel: add a named animation. Compile, save.
