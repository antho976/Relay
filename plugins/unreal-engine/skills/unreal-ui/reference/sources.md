# Sources and tags

- [tested]: measured by a script or a run. None in this skill.
- [source]: read in the Unreal Engine 5.9 source or config. Read, not run.
- [docs]: Epic's documentation or a standards body.
- [practice]: a studio, a talk, a practitioner's guide or a forum report. Not verified here.
- [judgement]: reasoning or arithmetic. Check it before you rely on it.
- No tag: common knowledge.

The C++ and Python samples were checked against headers. They were not compiled or run.

## Standards, guides and talks

- [docs] Microsoft, Xbox Accessibility Guideline 101, Text size (archived page): 26 px and 18 px at 1080p, body height, scaling to 200 %.
- [docs] W3C, WCAG 2.2: 1.4.3 Contrast (Minimum), 1.4.11 Non-text Contrast (seen only in a caption), 2.3.1 Three Flashes or Below Threshold.
- [docs] Netflix Partner Help, Timed Text Style Guide, General Requirements: 5/6 s to 7 s per event, two lines.
- [docs] Epic, CommonUI input routing, 5.9 documentation: the default config, and the advice not to use the standard input mode calls.
- [docs] Epic, UMG optimisation guide: invalidation boxes, retainer cost, volatile widgets. Search summary only.
- [practice] Secondary subtitle guides citing Netflix (20 characters a second, 42 a line) and the BBC (160 to 180 words a minute). Their conversions disagree.
- [practice] Naughty Dog, accessibility options post: subtitle size, background, colour, names; HUD scale and flashing.
- [practice] Dino Ignacio, GDC 2013, "Crafting Destruction: The Evolution of the Dead Space User Interface": interface in the world. Summary only.
- [practice] A Halo 3 HUD specification on a personal site; author not confirmed.
- [practice] One forum report on Slate tick time with invalidation boxes.

## Engine source (paths under `Engine/`)

Config: `Config/BaseEngine.ini` (viewport client, game user settings class, UI scale curve, subtitles switch).

Slate, `Source/Runtime/SlateCore`:
- `Public/Fonts/SlateFontInfo.h`, `Private/Fonts/FontCacheFreeType.cpp`: points and 96 dpi.
- `Private/Widgets/SWidget.cpp`, `Private/FastUpdate/WidgetProxy.cpp`: what a render transform invalidates.
- `Public/Input/NavigationReply.h`: navigation rules.
- `Private/SlateCoreClasses.cpp`: `Slate.Contrast`, `Slate.EnableGlobalInvalidation`. `Public/SlateGlobals.h`: the stat groups.
- `Private/Trace/SlateTrace.cpp`: the `slate` trace channel. `Plugins/Slate/SlateInsights`: its view.
- `Private/Debugging/ConsoleSlateDebugger*.cpp`: the `SlateDebugger` commands.
- `Public/Rendering/RenderingCommon.h`: colour-vision types. `Source/Runtime/SlateRHIRenderer/Private/SlateRHIRenderer.cpp` and `SlateRHIRenderingPolicy.cpp`: where the pass runs.

UMG, `Source/Runtime/UMG`:
- `Public/Blueprint/UserWidget.h`, `Private/Slate/SObjectWidget.cpp`: lifecycle, focus, animations.
- `Public/Components/`: `Widget.h`, `SlateWrapperTypes.h`, `ListView.h`, `WidgetComponent.h`, `RetainerBox.h`, `InvalidationBox.h`, `Image.h`. `Public/Blueprint/IUserObjectListEntry.h`, `WidgetBlueprintLibrary.h`, `WidgetLayoutLibrary.h`.
- `Private/Animation/UMGSequenceTickManager.cpp`: animations run on Slate's clock.

Engine and core, `Source/Runtime`:
- `Engine/Classes/GameFramework/`: `PlayerController.h` (input modes), `Controller.h` (`OnPossessedPawnChanged`), `GameUserSettings.h`.
- `Engine/Private/`: `GameViewportClient.cpp` (screenshot commands, OS scale), `UserInterface/CanvasItem.cpp`, `HUD.cpp` (safe zone), `GameInstance.cpp`.
- `ApplicationCore/Private/GenericPlatform/GenericApplication.cpp`: the safe zone ratio.
- `Core/Private/Internationalization/TextLocalizationManager.cpp`: culture options.
- `CoreUObject/Private/UObject/Obj.cpp` and `DeveloperSettings/Private/Engine/PlatformSettingsManager.cpp`: which ini file holds platform settings.

Editor:
- `Source/Editor/UMGEditor`: `Public/WidgetBlueprintEditorSubsystem.h`, `Classes/WidgetBlueprintFactory.h`, `Private/WidgetBlueprintCompiler.cpp` (binding errors), `Debugging/UMGDebuggerSubsystem.h`.
- `Source/Developer/AssetTools/Public/IAssetTools.h`: `AssetToolsHelpers`.
- `Source/Editor/BlueprintEditorLibrary/Public/BlueprintEditorLibrary.h`, `Plugins/Editor/EditorScriptingUtilities` (`EditorAssetLibrary.h`).
- `Source/Editor/LocalizationCommandletExecution`, `Source/Developer/Localization`: the gather commandlet and its config files.

## Plugins

- `Plugins/Runtime/CommonUI/Source/CommonInput`: `CommonInputSettings.h`, `CommonInputBaseTypes.h`, `CommonInputSubsystem.h` and `.cpp` (the cursor).
- `Plugins/Runtime/CommonUI/Source/CommonUI`: `CommonActivatableWidget.h`, `CommonUserWidget.h`, `CommonGameViewportClient.cpp`, `CommonButtonBase.h`, `CommonTabListWidgetBase.h`, `CommonActionWidget.h`, `CommonUITypes.h`, `CommonUIEditorSettings.h`, `Input/CommonUIInputTypes.h`, `Input/UIActionBindingHandle.h`, `Input/CommonBoundActionBar.h`, `Widgets/CommonActivatableWidgetContainer.h`, `Private/Input/UIActionRouterTypes.cpp` (focus), `Private/Input/CommonUIActionRouterBase.cpp`.
- `Plugins/EnhancedInput/Source/EnhancedInput/Public`: `UserSettings/EnhancedInputUserSettings.h`, `InputTriggers.h`, `EnhancedInputSubsystemInterface.h`.
- `Plugins/Runtime/ModelViewViewModel/Source`: `MVVMViewModelBase.h`, `MVVMSubsystem.h`, `MVVMGameSubsystem.h`, `View/MVVMView.h`, `MVVMBlueprintViewModelContext.h`.
- `Plugins/Experimental/Toolsets`: the headers and `.uplugin` files of the toolsets in `toolsets.md`, and the Python skill files named there.
- `Plugins/Experimental`: `SlateDebugger`, `WidgetFinder`, `WidgetExecutor`, `ModelContextProtocol`.
