# Engine toolsets for UI work

All of them run through `ue_toolset` (`unreal-pipeline` `reference/engine-tools.md`). [tested] on 5.9.0 where it says so, else read in the source [source].

## A screen, from nothing to a proven click [tested]

```json
{"calls":[
 {"tool":"WidgetBlueprintEditorSubsystem.CreateWidgetBlueprint","args":{"folderPath":"/Game/T","assetName":"WBP_Hud","parentClass":"/Script/UMG.UserWidget"},"as":"w"},
 {"tool":"WidgetBlueprintEditorSubsystem.CreateAndAddWidget","args":{"widgetBlueprint":"$w","widgetClass":"/Script/UMG.CanvasPanel","widgetDisplayName":"Root"},"as":"root"},
 {"tool":"WidgetBlueprintEditorSubsystem.CreateAndAddWidget","args":{"widgetBlueprint":"$w","widgetClass":"/Script/UMG.ProgressBar","widgetDisplayName":"Health","parentWidget":"$root.widget"},"as":"hp"},
 {"tool":"WidgetBlueprintEditorSubsystem.CreateAndAddWidget","args":{"widgetBlueprint":"$w","widgetClass":"/Script/UMG.Button","widgetDisplayName":"Play","parentWidget":"$root.widget"},"as":"btn"},
 {"tool":"WidgetBlueprintEditorSubsystem.CreateAndAddWidget","args":{"widgetBlueprint":"$w","widgetClass":"/Script/UMG.TextBlock","widgetDisplayName":"PlayText","parentWidget":"$btn.widget"},"as":"txt"},
 {"tool":"ObjectToolset.SetProperties","args":{"instance":"$hp.slot","values":"{\"LayoutData\":{\"Offsets\":{\"Left\":40,\"Top\":40,\"Right\":400,\"Bottom\":24},\"Anchors\":{\"Minimum\":{\"X\":0,\"Y\":0},\"Maximum\":{\"X\":0,\"Y\":0}},\"Alignment\":{\"X\":0,\"Y\":0}}}"}},
 {"tool":"ObjectToolset.SetProperties","args":{"instance":"$btn.slot","values":"{\"LayoutData\":{\"Offsets\":{\"Left\":0,\"Top\":0,\"Right\":260,\"Bottom\":80},\"Anchors\":{\"Minimum\":{\"X\":0.5,\"Y\":0.5},\"Maximum\":{\"X\":0.5,\"Y\":0.5}},\"Alignment\":{\"X\":0.5,\"Y\":0.5}}}"}},
 {"tool":"ObjectToolset.SetProperties","args":{"instance":"$hp.widget","values":"{\"Percent\":0.75,\"FillColorAndOpacity\":{\"R\":0.8,\"G\":0.1,\"B\":0.1,\"A\":1}}"}},
 {"tool":"ObjectToolset.SetProperties","args":{"instance":"$txt.widget","values":"{\"Text\":\"Play\"}"}},
 {"tool":"WidgetBlueprintEditorSubsystem.CompileWidgetBlueprint","args":{"widgetBlueprint":"$w"}},
 {"tool":"BlueprintDslToolset.Write","args":{"assetPath":"/Game/T/WBP_Hud","dsl":"(event `self.Play.OnClicked` (`ProgressBar.SetPercent` :`self` (`self.Health`) :`InPercent` 0.25))"}},
 {"tool":"WidgetBlueprintEditorSubsystem.CompileWidgetBlueprint","args":{"widgetBlueprint":"$w"}},
 {"tool":"AssetToolset.SaveAsset","args":{"assetPath":"/Game/T/WBP_Hud"}},
 {"tool":"WidgetBlueprintEditorSubsystem.ExportWidgetPreviewToPNG","args":{"widgetBlueprint":"$w","filename":"/tmp/hud.png"}}]}
```
Look at the picture: it shows the layout at 1920 x 1080, with no game behind it. Layout sits on the **slot** (`$btn.slot`), everything else on the widget.

Show it with this in some Blueprint's `ReceiveBeginPlay`, or in C++:
```
(bind pc (`GameplayStatics.GetPlayerController` 0))
(bind hud (`|CreateWidget` :`Class` "/Game/T/WBP_Hud.WBP_Hud_C" :`OwningPlayer` pc))
(`UserWidget.AddToViewport` :`self` hud)
(set `PlayerController.bShowMouseCursor` pc true)
```
Then click it in the running game:
```json
{"seconds":3,"input":[{"at":1,"click":"Play"}],
 "track":{"hp":"unreal.WidgetLibrary.get_all_widgets_of_class(world, unreal.UserWidget, True)[0].get_editor_property('Health').get_editor_property('percent')","texts":"screen()"},
 "expect":[{"that":"'Play' in texts","at":0.8},{"that":"hp < 0.3","by":2}]}
```
`click` takes the text or the name of a widget. `ue_play` opens the game in a window of its own for it (off-screen like the rest): in the level viewport other editor windows can lie over the button and the click is refused. A text that isn't on screen fails the test and tells you which texts are.

## Which one

| Toolset | Use it to | Not for |
|---|---|---|
| `WidgetBlueprintEditorSubsystem` | Build, animate and compile Widget Blueprints (`authoring.md`) | Runtime |
| `ue_play` with `click`, `input`, `screen()` | Prove that a screen works [tested] | |
| `WidgetFinderSubsystem`, `WidgetExecutorSubsystem` | Find live widgets and act on them: `StartService`, `Query` `and(type(SButton),has(text(Play)))`, then `Click`, `Type`, `PressKey`, `Focus`, `Drag`, `Screenshot` with the `ref` it gave [tested: Query, Click, Screenshot, CloseWindow] | Canvas drawing, packaged games |
| `CommonUIToolset` | Why a menu ignores the pad: `GetActivatableTree`, `GetInputRoutingState`, `GetFocusState`, `GetActionBindings`, the event log | Layout |
| `SlateDebuggerSubsystem` | Who moved the focus, with call stacks: `StartFocusRecording`, `GetFocusEvents` | Anything else |
| `UMGDebuggerSubsystem` | When widgets come and go: `StartWidgetLifetimeLogging`, `GetWidgetLifetimeEvents` | Values inside them |
| `WidgetStaticAnalysisToolset` | `DescribeWidget` (what differs from the defaults), `TraceWidgetPropertyOverrides`, `GetWidgetConnectionMap` [tested: DescribeWidget] | Runtime values, contrast |
| `MVVMToolset` | Viewmodels and bindings (`mvvm.md`) | What the player sees |

- Walk a menu with a pad: `PressKey` with `Gamepad_DPad_Down`, `Gamepad_FaceButton_Bottom`, then `GetFocusState`.
- Gameplay keys from `ue_play` or `InputToolset` never reach CommonUI actions: use `PressKey` there.
- Recorders see only what happens while they run. Input held by `KeyDown` is let go after 100 s.

Epic's guides, through `AgentSkillToolset.GetSkills`: `UMGBasicsSkill`, `WidgetAnimationSkill`, `AnalyzeWidgetNavigationSkill`, `DebugRuntimeUIBugSkill`, `MVVMWidgetBindingSkill`.
