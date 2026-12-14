# Symptoms and first checks for runtime UI

Start from what the player sees. Find the row, run its first check, and only then change code. The groups follow the engine's own debugging playbook [source, EditorToolset `debug_runtime_ui_bug.py`]. The tools are in `toolsets.md`.

## The table

| What the player sees | Group | First check |
|---|---|---|
| Doesn't appear, blank, or vanishes | Missing | Was it constructed (widget lifetime log)? Added to a stack or viewport, and activated? Is it or any parent Collapsed or Hidden? Opacity 0? Size 0? Is the widget class set? |
| Overlaps, cropped, off position, wrong at another aspect ratio | Layout | Anchors and alignment in the slot. Fill against Auto. A Size Box or Scale Box on the wrong level. A Safe Zone applied twice. A clipping parent (`Slate.ShowClipping 1`) |
| Too big or too small | Scale | Points taken for pixels. The UI scale at this resolution. Two Scale Boxes. The OS scale |
| Doesn't update, or stays after the event | Stale | Did the value change? Did the widget hear it? Was the state read once at construct? Was a delegate unbound when the widget was reused? A cache (below) |
| Wrong value, placeholder text, wrong icon | Wrong content | Read the live value and trace it back to the binding or row. In a list, does the entry reset every field? |
| Can't reach a button, focus lost, wrong glyph | Focus | Actual focus against the desired target. Who moved it last? Was a pad *button* pressed, so the game is in gamepad mode? |
| Does not react to a click | Hit test | What is on top at that point (`HitTest`)? A full-screen widget set to `Visible`? Is the button disabled, or a parent `HitTestInvisible`? |
| Flickers, or shows one frame late | Timing | Put the event logs in frame order. Did data come after the widget was shown? Was visibility corrected a tick later? |
| Opens twice, two copies | Duplicates | Constructed without Destructed. A delegate added in Construct and never removed. An async push with nothing blocking input while it loads |
| Can't go back, input dead | Soft lock | Which input config is active (`CommonUI.DumpInputConfig`)? Does the top screen handle Back? Did an error skip the deactivation? Was a screen removed with `RemoveFromParent`? |
| Cursor missing, or shown in play | Input mode | Was the last input a pad? CommonUI hides the cursor then. Which config has the top screen? Does other code call `SetInputMode`? |
| Behind something, or on top of a menu | Z-order | ZOrder, the stack it was pushed to, the order of children |
| Fine in the editor, wrong in the build | Packaging | Window size and OS scale. Assets loaded by a path in a string that were not cooked. Controller data of that platform |

## Before you change code

- Reproduce it first, and write the steps down. The recorders only see what happens while they run, so start them **before** you reproduce.
- Prove the cause with one change in the live session, then undo it. If setting Visibility on the live widget repairs the picture, the fault is in what drives visibility, not in layout.
- If focus is right after a refresh (`RefreshActiveRootFocus`), it was set before its target was ready.
- Lock the input type to take device changes out of the test: `CommonInput.AddInputTypeLock Test Gamepad`. Remove the lock afterwards.
- A missing redraw: turn the caches off one at a time. If the fault goes away, an invalidation does not reach the widget:

  ```text
  Slate.EnableGlobalInvalidation 0
  Slate.EnableInvalidationPanels 0
  Slate.EnableRetainedRendering 0
  ```

- Split screen: `DebugCreatePlayer 1` adds a second local player [source, `GameInstance.cpp`].
- Clean up: stop the recorders, remove the locks, put the console variables back.

## Causes that come back

- **Delegates bound in `NativeConstruct` and never removed.** The callback fires twice after the next add.
- **Pooled widgets with old state.** Stacks and lists reuse instances. The old pawn, item or delegate is still there after a respawn.
- **Subscribed after the event.** Read the state once on construct, then listen.
- **Data that arrives after the widget is shown.** Defaults show for a frame, or for good. Show a loading state, or refresh on arrival.
- **Built for player 0 only.** In split screen the second player sees nothing. Create per-player widgets from each controller.
- **Focus before the target is built, visible and enabled.** Slate refuses it and nothing tries again.
- **`RemoveFromParent` on a CommonUI screen** in place of `DeactivateWidget`. The router can keep its input config.
- **A modal without `bIsModal`.** Screens behind it still get actions, and focus can leave it.
- **A widget found by name.** The first match can be another instance. Check class and owner as well.
- **A collapsed widget that still catches the pointer** inside a cached region. `Slate.InvalidationRoot.VerifyHittestGrid 1` logs these [source].
- **Opacity 0 in place of Collapsed.** Invisible, and still clickable.

## Crashes while drawing

Read the call stack first. Common places: a texture or material released while a brush still uses it, shaping of complex scripts, and removing a child while its parent is being torn down [source, the playbook].

## Reporting

Say the steps, whether you reproduced it, the chain (event, UI decision, symptom), the fix, and what you did not confirm. Forcing Visibility or re-focusing on a timer hides the fault. Call that a workaround.
