# Engine toolsets and tools for UI work

5.9 ships toolsets that an agent calls through the editor's MCP server (plugin `ModelContextProtocol`, "Unreal MCP"). Most are in `Engine/Plugins/Experimental/Toolsets/`. All are experimental and can change. The names below were read from the source and not run [source]. Use `describe_toolsets` first, and copy names and argument fields from what it returns.

## Which one

| Tool source | On by default | Use it to | Not for |
|---|---|---|---|
| UMG editor subsystem (`UMGEditor.WidgetBlueprintEditorSubsystem`) | yes | Build, edit, animate and compile Widget Blueprints (`authoring.md`) | Runtime behaviour |
| `CommonUIToolset` | no | Find why a menu ignores the pad: tree, focus, routing, events | Layout |
| `SlateDebugger` subsystem | yes | Record who moved focus, with call stacks | Anything but focus |
| UMG debugger subsystem (`UMGEditor`) | yes | Log when widgets are constructed and destructed | Values inside them |
| `SlateInspectorToolset` | no | Read the live widgets, click, type, press pad keys, take pictures of one element | Canvas drawing, packaged games |
| `WidgetFinder` and `WidgetExecutor` | no | Find live widgets by a query, then act on them | Canvas drawing |
| `InputToolset` | no | Press gameplay keys and actions in the running game | Clicking UI |
| `WidgetStaticAnalysisToolset` | no | Read a Widget Blueprint without playing: tree, bindings, overrides | Runtime values, contrast |
| `MVVMToolset` | no | Viewmodels and view bindings (`mvvm.md`) | What the player sees |
| `BlueprintToolsets` | no | Create, compile and edit Blueprints | Widget trees |

Enable only what you use: every visible tool costs the agent context. The plugin `AllToolsets` pulls in everything.

## CommonUIToolset

All but the event log need a play session.

- Read: `GetActivatableTree`, `GetInputRoutingState` (mode, config, capture, device, held keys, focus), `GetFocusState` (actual focus against the wanted one), `GetActionBindings`.
- Event log: `StartEventLogging(bCaptureCallstacks=false, BufferSize=8192)`, `StopEventLogging`, `GetEventLoggingStatus`, `GetLoggedEvents`, `GetEventTimeline`.
- Act: `ActivateWidget(WidgetName, LocalPlayerIndex=-1)`, `DeactivateWidget`, `RefreshActiveRootFocus`, `SetInputTypeLock(InputType, Reason, LocalPlayerIndex)`, `RemoveInputTypeLock`, `SetTreeVisualization`.

## Recorders

- **Focus** (SlateDebugger): `StartFocusRecording(bCaptureCallstack=true, ...)`, `StopFocusRecording`, `GetFocusEvents`, `GetFocusTimeline`, `GetCurrentFocus`, `ReconstructFocusPath(WidgetName, OccurrenceFromEnd=0)`.
- **Widget lifetime** (UMG debugger): `StartWidgetLifetimeLogging(BufferSize=16384, bCaptureInvalidations=false)`, `StopWidgetLifetimeLogging`, `GetWidgetLifetimeEvents(NameFilter, ClassFilter, EventTypeFilter, MaxCount=100, PlayerFilter=-1)`.

Both see only what happens while they run.

## SlateInspectorToolset

- Read: `Snapshot` (a tree with a reference and a screen box per element), `GetUMGInfo`, `HitTest`, `Screenshot` (one element), `WaitFor`, `Windows`, `LastRefusal`, `Observe`, `Unobserve`, `ListObservers`.
- Act: `Click`, `Hover`, `Focus`, `Scroll`, `Drag`, `Type`, `PressKey`, `KeyDown`, `KeyUp`, `AnalogInput`, `SelectOption`, `FillForm`, `MouseDown`, `MouseUp`, `MouseMove`, `MouseMoveTo`, `TouchStart`, `TouchMove`, `TouchEnd`, `ReleaseHeldInput`.

`Snapshot` leaves out collapsed and hidden widgets. If a widget is missing there, look in the lifetime log. When an action returns false, `LastRefusal` says why. Held input is let go after 100 s without a call (`SlateInspectorToolset.HeldInputTimeoutSeconds`).

`PressKey` with names such as `Gamepad_DPad_Down` and `Gamepad_FaceButton_Bottom` is the way to walk a menu with a pad.

`WidgetFinder` (`GetQuerySyntax`, `StartService`, `Query`, `WaitForQuery`, `Highlight`) and `WidgetExecutor` (`Click`, `Type`, `PressKey`, `Focus`, `Drag`, `HitTest`, `Screenshot` and more) do a similar job with a query language, and a refused action returns its reason.

## InputToolset

`ApplyInput` presses several keys or actions together, holds them, and lets them go. The duration belongs to the **request**, not to each entry:

```json
{"request": {"entries": [{"key": {"keyName": "SpaceBar"}, "value": {"x": 1, "y": 0, "z": 0}}], "durationSeconds": 0.2}}
```

- It needs no window focus, and a UI input mode does not stop it. CommonUI actions never see it, so use the Slate tools for buttons.
- Read the result: `HeldTicks`, `HandledTicks`, the action each key maps to, and `bHasHandler`. `HandledTicks` 0 means no handler ran. While the game is paused, only bindings that run when paused answer.
- `IsInputApplied` says whether a key is held.
- Runtime module, not in Shipping. It cannot reach a client in another process.

## WidgetStaticAnalysisToolset

`DescribeWidget`, `GetWidgetTreeDepth`, `TraceWidgetPropertyOverrides` (who writes a property), `GetWidgetConnectionMap` (all bindings, also the polled ones), `GetViewModelConnectionMap`. Reads assets only. Its colours are linear and leave out gamma, contrast and animation, so measure contrast on a capture.

## MVVMToolset

- Viewmodels: `CreateViewModel`, `AddViewModelProperty`, `ListViewModels`, `ListWidgetViewModels`, `AddViewModelToWidget`.
- Bindings: `CreateViewBinding`, `ListWidgetViewBindings`, `RemoveWidgetViewBinding`, `SetWidgetViewBindingEnabled`, `SetBindingMode`, `ListBindableWidgetProperties`, `ListClassBindableFields`, `ListPropertyPathBindableFields`, `DescribeBindableField`.
- Conversions: `ListConversionFunctions`, `ListBindingConversionOptions`, `SetConversionFunctionArgumentLiteral`, `SetConversionFunctionArgumentPath`, `ClearConversionFunctionArgumentPath`.
- Events: `CreateViewEventBinding`, `ListWidgetViewEvents`, `ListWidgetViewEventBindings`, `SetEventBindingArgumentLiteral`, `SetEventBindingArgumentPath`.
- Collections: `AddPanelViewModelExtension`, `AddListViewViewModelExtension`, `ListWidgetViewModelExtensions`.
- Conditions: `AddViewCondition`, `ListViewConditions`, `SetViewConditionOperation`, `RemoveViewCondition`.
- Preview and config: `SetWidgetPreviewActive`, `GetWidgetPreviewActive`, `ReadPreviewWidgetProperty`, `GetWidgetViewConfig`, `SetWidgetViewConfig`, `FixupMVVMData`.

## Instruction files worth reading

The engine ships procedures for agents as Python files. Read the one for your job:

- EditorToolset, `Content/Python/editor_toolset/skills/`: `umg_basics.py`, `widget_animation.py`, `analyze_widget_navigation.py`, `debug_runtime_ui_bug.py`, `blueprint_basics.py`, `create_editor_utility_widget.py`.
- MVVMToolset, `Content/Python/mvvm_toolset/skills/widget_binding.py`.

## The unreal MCP server's `ue_*` tools

| Tool | In UI work |
|---|---|
| `ue_project_info`, `ue_search_assets` | What exists already |
| `ue_python` | Everything in `authoring.md` |
| `ue_data_table` | The CommonUI input table, subtitle tables |
| `ue_blueprint_info` | Read a Blueprint |
| `ue_build`, `ue_run_tests` | Compile the module, run automation tests |
| `ue_play`, `ue_screenshot` | A session, and a picture of it |
| `ue_console` | `SlateDebugger`, `Slate`, `CommonUI` and `stat` commands |
| `ue_log` | Filter on `Error` and `Warning` after each compile |
| `ue_profile` | Frame cost |

Check the schema in your client before the first call.
