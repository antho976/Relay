# CommonUI: setup, screens and input routing

CommonUI replaces "call SetInputMode and hope" with a router. It activates one screen at a time, sends UI input only to the active screen's tree, and asks that screen which input mode it wants. Use it when the game ships on a gamepad or has more than one stacked menu. It is an engine plugin, off by default, and not beta [source, `CommonUI.uplugin`].

`CommonGame` (`UPrimaryGameLayout`, `PushContentToLayer_ForPlayer`) belongs to Epic's Lyra sample, not to the engine. If the project does not contain it, build the small root layout below.

## Setup

Every step can be done by an agent: ini text, or Blueprint classes made from Python (`authoring.md`).

1. **Plugin.** In the `.uproject`: `{ "Name": "CommonUI", "Enabled": true }`. Restart the editor. Modules: `CommonUI`, `CommonInput`, and `EnhancedInput` for Input Actions.
2. **Viewport client.** In `Config/DefaultEngine.ini`:

   ```ini
   [/Script/Engine.Engine]
   GameViewportClientClassName=/Script/CommonUI.CommonGameViewportClient
   ```

   A project with its own viewport client must derive it from `UCommonGameViewportClient`. This class hands key input to the router, so without it Back and all other UI actions are dead [source, `CommonGameViewportClient.cpp`]. The check that would log this, `CommonUI.Debug.CheckGameViewportClientValid`, is off by default. Turn it on when a pad does nothing.
3. **Input table.** A Data Table with the row struct `/Script/CommonUI.CommonInputActionDataBase`. Rows at least: `Confirm` (`Gamepad_FaceButton_Bottom`, `Enter`) and `Back` (`Gamepad_FaceButton_Right`, `Escape`), plus `TabLeft` and `TabRight` on the shoulders. Each row has a display name and key info for keyboard, gamepad and touch (`KeyboardInputTypeInfo`, `DefaultGamepadInputTypeInfo`, `TouchInputTypeInfo`). Fill it with `ue_assets export/import` or `unreal.DataTableFunctionLibrary`, then read the rows back.
4. **Input data.** A Blueprint subclass of `UCommonUIInputData`. Set `DefaultClickAction` and `DefaultBackAction` to the rows above. With Enhanced Input support on, it has `EnhancedInputClickAction` and `EnhancedInputBackAction` as well.
5. **Controller data.** One Blueprint subclass of `UCommonInputBaseControllerData` per device family: `InputType`, `GamepadName` (such as `Generic` or `XSX`), and the list `InputBrushDataMap` of key and icon. A key with no entry shows a blank icon.
6. **Common Input settings.** In `Config/DefaultGame.ini` (Project Settings, Game, Common Input Settings):

   ```ini
   [/Script/CommonInput.CommonInputSettings]
   InputData=/Game/UI/Input/B_CommonInputData.B_CommonInputData_C
   bEnableEnhancedInputSupport=False

   [CommonInputPlatformSettings_Windows CommonInputPlatformSettings]
   DefaultInputType=MouseAndKeyboard
   bSupportsMouseAndKeyboard=True
   bSupportsGamepad=True
   DefaultGamepadName=Generic
   +ControllerData=/Game/UI/Input/B_Input_KBM.B_Input_KBM_C
   +ControllerData=/Game/UI/Input/B_Input_Generic.B_Input_Generic_C
   ```

   - These are class paths, so they need the `_C`.
   - Controller data is kept per platform, one section per platform name. The editor writes the section of the platform it runs on to `DefaultGame.ini`. Other platforms go to `Config/<Platform>/<Platform>Game.ini`, or to `Platforms/<Platform>/Config/` for platform extensions [source, `Obj.cpp`, `PlatformSettingsManager.cpp`]. An editor on Linux and a game on Windows need both.
   - Click and Back are not set here. They are in the input data of step 4.
7. **Enhanced Input support, optional.** `bEnableEnhancedInputSupport=True` needs an editor restart. Buttons and screens can then use `UInputAction` assets in place of table rows. Use one scheme per project.
8. **Styles.** Blueprint subclasses of `UCommonTextStyle`, `UCommonButtonStyle` and `UCommonBorderStyle`. Project Settings, Plugins, Common UI Editor holds the template styles that new widgets start with.
9. **Root layout.** One widget per local player, with named stacks.

## Root layout

```cpp
// MyRootLayout.h
#pragma once
#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "MyRootLayout.generated.h"

class UCommonActivatableWidget;
class UCommonActivatableWidgetStack;

UCLASS(Abstract)
class MYGAME_API UMyRootLayout : public UCommonUserWidget
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category = "UI")
    UCommonActivatableWidget* PushGame(TSubclassOf<UCommonActivatableWidget> ScreenClass);
    UFUNCTION(BlueprintCallable, Category = "UI")
    UCommonActivatableWidget* PushMenu(TSubclassOf<UCommonActivatableWidget> ScreenClass);
    UFUNCTION(BlueprintCallable, Category = "UI")
    UCommonActivatableWidget* PushModal(TSubclassOf<UCommonActivatableWidget> ScreenClass);

protected:
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UCommonActivatableWidgetStack> GameLayer;    // HUD
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UCommonActivatableWidgetStack> MenuLayer;    // pause, settings
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UCommonActivatableWidgetStack> ModalLayer;   // confirmations
};
```

```cpp
// MyRootLayout.cpp
#include "MyRootLayout.h"
#include "CommonActivatableWidget.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

UCommonActivatableWidget* UMyRootLayout::PushGame(TSubclassOf<UCommonActivatableWidget> ScreenClass)
{
    return GameLayer->AddWidget(ScreenClass);   // null when the class is null
}
UCommonActivatableWidget* UMyRootLayout::PushMenu(TSubclassOf<UCommonActivatableWidget> ScreenClass)
{
    return MenuLayer->AddWidget(ScreenClass);
}
UCommonActivatableWidget* UMyRootLayout::PushModal(TSubclassOf<UCommonActivatableWidget> ScreenClass)
{
    return ModalLayer->AddWidget(ScreenClass);
}
```

Blueprint side: an Overlay with three Common Activatable Widget Stack children named `GameLayer`, `MenuLayer` and `ModalLayer`, in that order (later ones draw on top), all Fill. The transition takes 0.4 s by default. Set it to 0.1 to 0.2 s on the stack. `TransitionType` is set in the designer or from Python; C++ only has `SetTransitionDuration` [source].

Create it as in "HUD ownership" in `cpp-widgets.md`, with `AddToPlayerScreen(1000)`, then push the HUD screen to `GameLayer`.

To fill a screen before it activates, in a `.cpp` that includes both headers:

```cpp
MenuLayer->AddWidget<UMyConfirmScreen>(ConfirmClass, [&](UMyConfirmScreen& Screen)
{
    Screen.SetMessage(Message);
});
```

Stacks **pool** their widgets. A pushed screen can be an old instance with old state, so set everything in that lambda or in `NativeOnActivated` [source].

## A screen

```cpp
// MyScreen.h
#pragma once
#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "MyScreen.generated.h"

UCLASS(Abstract)
class MYGAME_API UMyScreen : public UCommonActivatableWidget
{
    GENERATED_BODY()
public:
    UMyScreen();
    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
    virtual UWidget* NativeGetDesiredFocusTarget() const override;
    virtual void NativeOnActivated() override;
    virtual void NativeOnDeactivated() override;

    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> DefaultFocus;
};
```

```cpp
// MyScreen.cpp
#include "MyScreen.h"
#include "Input/CommonUIInputTypes.h"

UMyScreen::UMyScreen()
{
    bIsBackHandler = true;       // closes on Back. The HUD screen must not set this
    bAutoRestoreFocus = true;    // after a dialog, back to the button that opened it
}

TOptional<FUIInputConfig> UMyScreen::GetDesiredInputConfig() const
{
    return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
}

UWidget* UMyScreen::NativeGetDesiredFocusTarget() const
{
    return DefaultFocus ? DefaultFocus.Get() : Super::NativeGetDesiredFocusTarget();
}

void UMyScreen::NativeOnActivated()
{
    Super::NativeOnActivated();     // then read the model; a pause screen pauses here
}

void UMyScreen::NativeOnDeactivated()
{
    Super::NativeOnDeactivated();   // and unpauses here
}
```

- **Back.** With `bIsBackHandler`, `NativeOnHandleBackAction` calls the Blueprint event, and if that does not handle it, deactivates the screen [source]. A screen with unsaved changes overrides it.
- **Close** with `DeactivateWidget()`. The stack removes the screen and activates the one below.
- **Dialogs.** Set `bIsModal`. The dialog becomes its own root for input, so the screens behind it get no actions [source].
- **The HUD screen** returns `FUIInputConfig(ECommonInputMode::Game, EMouseCaptureMode::CapturePermanently)` and stays active in `GameLayer`. When no screen is active, CommonUI does not put back the mode from before the first one [source, the comment on `BP_GetDesiredInputConfig`]. This HUD screen is what gives the game its input back.
- Without an override of `GetDesiredInputConfig`, the default applies while `bEnableDefaultInputConfig` is on (it is): Menu, no capture [source].
- Never call `APlayerController::SetInputMode` for these screens.

## Input configs

`FUIInputConfig(Mode, Capture, bHideCursorDuringViewportCapture = true)`, or with an `EMouseLockMode` as third argument.

| Type | Values |
|---|---|
| `ECommonInputMode` | `Menu` (UI only), `Game`, `All` (both) |
| `EMouseCaptureMode` | `NoCapture`, `CapturePermanently`, `CapturePermanently_IncludingInitialMouseDown`, `CaptureDuringMouseDown`, `CaptureDuringRightMouseDown` |
| `EMouseLockMode` | `DoNotLock`, `LockOnCapture`, `LockAlways`, `LockInFullscreen` |

It also has `bIgnoreMoveInput` and `bIgnoreLookInput`.

## Focus comes back by itself

The router focuses the top active screen when that screen activates, **and every time the input device changes** [source, `UIActionRouterTypes.cpp`]. So a click on the world followed by a pad button brings focus back. Plain UMG does not do this. It tries, in order:

1. The control that had focus before, if `bAutoRestoreFocus` is on. It is **off** by default.
2. The desired focus target: your override, then the Blueprint function, then the Desired Focus Widget property.
3. Whatever is already focused inside the screen.
4. The screen itself, if it is focusable.
5. The game viewport. Now the pad has nothing to press.

`RequestRefreshFocus()` runs it again, for a screen whose buttons arrive late. A stick alone does not switch the game to gamepad mode; a button does [source, the debugging playbook].

## The cursor hides by itself

When the device becomes a gamepad, the input subsystem hides the platform cursor, and it brings it back for the mouse. This does not depend on the screen's config. `CommonInput.EnableGamepadPlatformCursor 1` turns it off [source, `CommonInputSubsystem.cpp`]. The config decides the rest: `NoCapture` and `CaptureDuringMouseDown` show the cursor, the `CapturePermanently` modes hide it unless the third argument of the config is false.

## Buttons, prompts and actions

- `UCommonButtonBase` is the button base. In `NativeOnInitialized`: `ConfirmButton->OnClicked().AddUObject(this, &UMyScreen::HandleConfirm);`
- To fire a button from a pad key anywhere on the screen: `SetTriggeringInputAction(FDataTableRowHandle)`, or `SetTriggeringEnhancedInputAction(UInputAction*)`.
- `UCommonActionWidget` shows the icon of an action and changes with the device by itself. Use it for every prompt: `SetInputAction` or `SetEnhancedInputAction`.
- `UCommonBoundActionBar` lists the prompts of the active screen. Its `ActionButtonClass` is a Blueprint of `UCommonBoundActionButton`.
- `UCommonTextBlock` takes a text style.
- An action with no button: `RegisterUIActionBinding(FBindUIActionArgs(Row, FSimpleDelegate::CreateUObject(this, &UMyScreen::HandleSort)))`. The first argument is a table row, an `FUIActionTag` or a `const UInputAction*`. The bindings of a widget go away when it is destructed [source]. Keep the `FUIActionBindingHandle` and call `Unregister()` to remove one earlier.

## Tabs

`UCommonTabListWidgetBase`: `SetLinkedSwitcher(UCommonAnimatedSwitcher*)`, then `RegisterTab(TabId, ButtonClass, ContentWidget)`, then `SelectTabByID`. Set the next and previous tab actions (the shoulder buttons) and `bAutoListenForInput` on the list. `UCommonActivatableWidgetSwitcher` is a switcher that also activates its pages.

## Device changes

```cpp
#include "CommonInputSubsystem.h"

if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
{
    Input->OnInputMethodChangedNative.AddUObject(this, &UMyPrompt::HandleDeviceChanged);   // void (ECommonInputType)
    HandleDeviceChanged(Input->GetCurrentInputType());
}
```

Remove it with `RemoveAll(this)` in `NativeDestruct`.

## When it fails

| Symptom | Cause |
|---|---|
| Back and Confirm do nothing, the pad is ignored | Viewport client not set, `InputData` not set, or its click and back rows empty |
| Blank button icons | No controller data for this platform and device, or the key is missing in it. A missing platform section |
| The game moves under an open menu | The screen's config is `All` or `Game`, or the menu is not the active screen |
| The game is dead after a menu closes | No active HUD screen with a `Game` config, or the menu was removed with `RemoveFromParent` |
| Two menus react to one press | Both are active, in different stacks. Dialogs go in the layer above and are modal |
| Focus lost after a dialog | `bAutoRestoreFocus` off and no desired focus target |
| Focus right with the mouse, wrong with the pad | The target is collapsed, disabled or not focusable |
| A screen shows old data | A pooled instance that was not reset |

Console, not in Shipping [source]: `CommonUI.DumpActivatableTree`, `CommonUI.DumpInputConfig`, `CommonUI.Debug.TraceConfigChanges 1`, `CommonUI.Debug.WarnDesiredFocusNotImplemented 1`, `CommonInput.AddInputTypeLock Test Gamepad`, `CommonInput.RemoveInputTypeLock Test`. The toolset that reads the same state is in `toolsets.md`.
