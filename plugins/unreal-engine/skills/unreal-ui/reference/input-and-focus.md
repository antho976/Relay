# Input modes, focus and gamepad navigation

Two systems can decide where input goes. CommonUI decides per screen (`commonui.md`). In plain UMG the controller's input mode decides. Use CommonUI for any menu a pad must reach, and plain UMG for a simple overlay or a project without CommonUI. Never use both: `SetInputMode` and active CommonUI screens fight [docs].

## Plain UMG input modes

```cpp
// A full-screen menu
FInputModeUIOnly Mode;
Mode.SetWidgetToFocus(MenuWidget->TakeWidget());
Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
PC->SetInputMode(Mode);
PC->SetShowMouseCursor(true);

// Back to play
PC->SetInputMode(FInputModeGameOnly());
PC->SetShowMouseCursor(false);

// A clickable HUD while play goes on
FInputModeGameAndUI GameAndUI;
GameAndUI.SetWidgetToFocus(ClickableWidget->TakeWidget());
GameAndUI.SetHideCursorDuringCapture(false);
PC->SetInputMode(GameAndUI);
```

- UI only: the game gets no input. The key that opened the menu does not reach the pawn either, so the menu must close itself.
- Game and UI: the UI gets the first chance, the game gets the rest.

## Giving focus

- `SetFocus()` focuses for the widget's owning player. `SetUserFocus(PC)` names the player. `SetKeyboardFocus()` is keyboard only.
- The target must be in the viewport, visible, enabled and focusable. Otherwise Slate refuses, by default without a log line [source]. `SlateDebugger.Event.Start` makes the refusal show up as a warning.
- Buttons are focusable. A `UUserWidget` is not until `SetIsFocusable(true)`, or Is Focusable in the class defaults. The setter works at run time for a user widget [source, `SObjectWidget.cpp`], although the deprecation text on the raw field says it does not.
- A user widget has a **Desired Focus Widget** (`SetDesiredFocusWidget`). Focus on the user widget goes on to it.
- Focus after the widget is added, not in its constructor. When the content is built a frame later, focus a frame later.

## Navigation

Each widget has a rule per direction (Details, Navigation) [source, `NavigationReply.h`]:

| Rule | Does |
|---|---|
| `Escape` | The default. Goes to the nearest widget by geometry, also outside this panel |
| `Stop` | Stays |
| `Wrap` | Goes to the other end of the panel |
| `Explicit` | Goes to a named widget. Use it where geometry jumps wrong |
| `Custom`, `CustomBoundary` | Calls your function, always or only at the edge |

From code: `SetNavigationRuleBase(EUINavigation::Down, EUINavigationRule::Stop)`, `SetNavigationRuleExplicit(EUINavigation::Right, Widget)`, `SetNavigationRuleCustom`, `SetNavigationRuleCustomBoundary`. `SetNavigationRule` is deprecated.

`GetContainerWidgetNavigationDoc` in the UMG editor subsystem says how a given panel handles navigation.

## Soft locks

A soft lock is a screen the pad cannot leave. The usual causes [practice]:

1. Nothing has focus after the screen opens.
2. Focus does not go back to the control that opened a dialog.
3. A dialog takes input and has no Back.
4. The focused control was collapsed, disabled or removed, for instance the last item of a list.
5. In Game and UI mode, a click on the world took focus. CommonUI brings it back on the next pad button. In plain UMG you must do it: on a gamepad key with nothing focused, focus the screen again.

Test every screen with the pad alone. Focus must be visible at all times, so style the focused state and not only hover.

## Finding who has focus

- Widget Reflector: the console command `WidgetReflector`, or Tools, Debug, Widget Reflector. It shows the widget under the cursor and the focus path. It opens a window, so do not use it where nobody should see one. `WidgetReflector.TakeSnapshot` writes a file instead [source].
- `SlateDebugger.Event.Start` logs focus changes and refusals, next to clicks and navigation. `SlateDebugger.Event.CaptureStack 1` adds who did it. `SlateDebugger.Event.Stop` ends it.
- From a toolset: `GetFocusState` in CommonUIToolset compares the actual focus with the wanted one. The SlateDebugger subsystem records focus changes with call stacks (`toolsets.md`).
