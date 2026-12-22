# UI performance

UI is rarely the slowest thing in a game, but a HUD that rebuilds or redraws every frame costs a visible share. Measure, fix the largest cost, measure again.

## Measure

| Tool | Shows |
|---|---|
| `stat slate` | Slate's time per frame: tick, paint, and counts of widgets and batches. `stat slateverbose` has more |
| Unreal Insights with `-trace=default,slate` | Which widgets were invalidated and why. The view for it is the Slate Insights plugin, off by default [source, `SlateTrace.cpp`, `SlateInsights.uplugin`] |
| `ue_profile` | The whole frame. Compare the HUD on and off |
| Widget Reflector (`WidgetReflector`) | The live widgets, and toggles for invalidation and painting |
| `Slate.ShowBatching 1`, `Slate.ShowOverdraw 1` | Draw batches and overdraw on screen |
| `SlateDebugger.Invalidate.Start`, `SlateDebugger.Paint.Start` | Draws a box on each widget that was invalidated or painted. `.Stop` ends it |

For the log form of invalidations:

```text
SlateDebugger.Invalidate.bLogInvalidatedWidget 1
SlateDebugger.Invalidate.SetInvalidateWidgetReasonFilter Layout
SlateDebugger.Invalidate.Start
```

Reasons: Layout, Paint, Volatility, ChildOrder, RenderTransform, Visibility, or Any. A HUD invalidates every frame, so filter, and stop it afterwards.

## What costs the most

| Cost | Fix |
|---|---|
| **Property bindings** (the Bind menu). Polled every frame on the game thread | Set the value from an event. A viewmodel field is not polled |
| Tick in widgets | Events and timers. `meta = (DisableNativeTick)` on the class |
| Text set every frame | Set it only when the value changes. Shaping and measuring text is slow |
| Lists that create a widget per item | List View or Tile View: only visible rows exist, and they are reused |
| Creating a screen when it opens | Create once and reuse, or let a CommonUI stack pool it |
| Full-screen translucent layers | Remove covered layers, keep translucent ones small |
| Deep nesting and canvases inside lists | Overlays and boxes, and flat trees |
| Many world-space widgets | Each one in `World` space has its own render target. Use `Screen` for name tags. Slow the rest with `SetRedrawTime` or `SetManuallyRedraw` |
| Item textures loaded with the HUD | Soft references, loaded when shown |

## Visibility

`ESlateVisibility` has five values [source, `SlateWrapperTypes.h`]:

| Value | Takes space | Drawn | Clickable |
|---|---|---|---|
| `Visible` | yes | yes | yes |
| `Collapsed` | no | no | no |
| `Hidden` | yes | no | no |
| `HitTestInvisible` | yes | yes | no, nor its children |
| `SelfHitTestInvisible` | yes | yes | no, but its children are |

`Collapsed` is the cheapest, because it skips layout. Use `Hidden` only when the layout must not move. Give decorative containers one of the last two.

## Caching

- **Invalidation box.** Caches layout and drawing of its subtree until something inside changes. Put the static parts of a HUD in one. `SetCanCache(bool)`.
- **Volatile.** `ForceVolatile(true)`, or Is Volatile in the designer, for a widget that changes every frame. It is redrawn alone and does not break the cache around it.
- **Retainer box.** Renders its content to a texture, every Nth frame with `RenderOnPhase` and `PhaseCount`, or on invalidation, and can run a material over the result. It costs memory and a redraw. Use it for an effect, or for a large panel that may update slowly [docs]. From code: `SetRenderingPhase(Phase, TotalPhases)` and `RequestRender()`.
- **Global invalidation.** `Slate.EnableGlobalInvalidation`, off by default [source]. It makes the whole window one cache. Turn it on only with a full test: its faults show as UI that does not update.

### Render transform against layout

A render transform (translation, scale, rotation, shear) is applied after layout. It does not change the widget's desired size and moves no neighbour. That is why it is right for animation, and why a widget that is scaled up overlaps what is next to it.

It is not free inside a cache. Changing it invalidates the widget with the reasons Layout and RenderTransform, and the parent is marked for layout as well [source, `SWidget.cpp`, `WidgetProxy.cpp`]. `SetRenderOpacity` invalidates only Paint, so a fade is the cheapest animation. Put a widget that moves all the time outside the invalidation box, or make it volatile.

## A slow screen, step by step

1. Measure with the HUD on and off.
2. Look for work every frame: property bindings, Tick, text that is set again.
3. Look for a list that makes a widget per item.
4. Read the invalidation log. Make the noisy widget volatile, or move it out of the cached box.
5. Look at overdraw.
6. Measure again in a packaged Test build, and write both numbers down.
