---
name: unreal-ui
description: Game UI in Unreal Engine 5.9 with UMG, CommonUI, Slate and MVVM. Use it for any HUD, menu, pause, settings, inventory, subtitles or button prompts, for gamepad and focus, name tags, text size, translation and UI cost. Load it when a widget does not show, update or react, focus is lost, the cursor is wrong, Back does nothing, text has the wrong scale, or a Widget Blueprint must be built or checked from C++ or Python.
---

# Game UI in Unreal Engine 5.9

Load this before you choose how a screen is drawn, before you write widget code, and before you report UI work as done. Tags such as [source] are defined in `reference/sources.md`.

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_play,mcp__unreal__ue_screenshot,mcp__unreal__ue_blueprint_info,mcp__unreal__ue_search_assets,mcp__unreal__ue_python,mcp__unreal__ue_console`.

| Tool | What it gives you |
|---|---|
| `ue_play` | play the game: press keys, take pictures, read values while it runs |
| `ue_screenshot` | a picture from any place in the level |
| `ue_blueprint_info` | read a Blueprint's variables, functions and graphs; `compile: true` checks it |
| `ue_search_assets` | find assets by name, class or folder |
| `ue_python` | run Python in the editor: create, change and save assets |
| `ue_console` | one console command or variable |

For widget trees and view models the engine has agent tools of its own, in a running editor: `reference/toolsets.md`.

## Which page to read when

| If you are about to... | Read |
|---|---|
| Write a widget class, bind widgets, fill a list, build a HUD or a world-space widget | `reference/cpp-widgets.md` |
| Create or edit a Widget Blueprint or a widget animation from Python or a toolset | `reference/authoring.md` |
| Build a menu, pause, settings or any screen a pad must navigate | `reference/commonui.md`, then `reference/input-and-focus.md` |
| Decide where input goes, set focus, or fix a soft lock | `reference/input-and-focus.md` |
| Add settings, a menu flow, a resolution option or remapping | `reference/menus-and-settings.md` |
| Connect a screen to game data with viewmodels | `reference/mvvm.md` |
| Put text on screen, translate it, or show subtitles | `reference/text-and-localization.md` |
| Measure or cut UI cost | `reference/performance.md` |
| Diagnose a UI bug from what the player sees | `reference/symptoms.md` |
| Look up a size, a contrast figure or a timing limit | `reference/numbers.md` |
| Build one feature: device prompts, colour vision, safe area, captures, diegetic screens | `reference/recipes.md` |
| Pick an engine toolset or an MCP tool for a step | `reference/toolsets.md` |
| Check where a claim came from | `reference/sources.md` |

Related skills: `unreal-cpp` for C++ conventions, `unreal-blueprints` for Blueprint assets, `unreal-gameplay-framework` for who owns a HUD, `unreal-gas` for attribute values, `unreal-multiplayer` for UI on a client, `unreal-performance` for profiling, `unreal-audio` and `unreal-narrative` for subtitles, `unreal-materials-vfx` for render-target screens, `unreal-pipeline` for builds.

## First checks in a project

1. `ue_project_info`: are `CommonUI` or `ModelViewViewModel` enabled? Is there already a root layout or a HUD class? Match what exists. Do not bring CommonUI into a project that uses plain UMG on purpose without asking.
2. `ue_search_assets` for the class `WidgetBlueprint`, to find the existing widgets and their folder.
3. Read the module's `.Build.cs` for `UMG`, `Slate`, `SlateCore`, `CommonUI` and `CommonInput`.

## What good looks like

It shows the one number the player needs now, in the same place every time, and hides when nothing needs it. It reads at the distance the player sits. Every press gets an answer in the same frame: hover, press and focus states, and a sound. Confirm and Back are the same button everywhere. It works with a pad and with a mouse, and no screen is a dead end.

An agent can build all of it alone: C++ classes, the widget tree, bindings, animations, styles, ini settings, and the tests with real key and pad presses. These parts stay weak, so say so in the report:

- Feel judged from still pictures. A still cannot show a flicker, a slow fade or a shake.
- The personality of a typeface, and button glyph art.
- Whether a line can be read in a rush. Rules give limits, not comprehension.
- Cost in milliseconds. Measure it in the build you ship, not in the editor alone.

## Choose a way

| Need | Pick | Why | Not when |
|---|---|---|---|
| Health, ammo, one objective, always on | A UMG HUD. Canvas drawing (`AHUD::DrawHUD`) only for debug or a HUD built in code alone | The inspection tools, styles and animations work on widgets | Canvas: anything the player must focus or click |
| Pause, settings, inventory, title, every menu | CommonUI activatable screens with C++ bases | Focus, Back, input mode per screen, glyphs per device | A single overlay in a project without CommonUI |
| Screens that exist in the world (a monitor, a device in the hand) | A widget component in world space, or a render target on a mesh | Keeps the player in the scene. Dead Space put much of its interface in the world [practice] | Information needed in under a second |
| Name tags, hit direction, world prompts | Screen-space widgets at projected positions | Readable from any angle, cheap | Many marks at once. Cap them |
| Inventory, stats, data-heavy lists | MVVM (beta in 5.9), or delegates | Declared bindings, no polling | A small HUD or a prototype. Use delegates |

Put a fact in the world when the player already looks at the thing. Put it on the flat layer when a wrong reading costs the player the scene.

## Steps that work

1. Write one page per screen: what the player must know in half a second, what hides, which key and pad button do what, and which text is longest.
2. Set up CommonUI before the first menu: plugin, viewport client, input data, controller data (`reference/commonui.md`). A missing viewport client fails without a message [source].
3. Write the C++ base with `BindWidget` fields (`reference/cpp-widgets.md`). Then build the tree, compile and check it from Python (`reference/authoring.md`).
4. Finish one complete screen first. Pause is a good choice, because it touches focus, Back, input routing and game pausing. Test it with a pad alone before you build the second.
5. Lay out on a 1920 by 1080 page and let the engine's UI scale do the rest.
6. Keep fonts, colours and button looks in style assets (`UCommonTextStyle`, `UCommonButtonStyle`, `UCommonBorderStyle`) or one data asset. Never style button by button.
7. Capture each state at 1280x720, 1920x1080, 2560x1440 and one ultrawide size, and once with the longest language.
8. List what each screen does with a wrong input: a second press of the close key, a pad button during a dialog, a device change in the middle of a prompt. Test every item.

The `ue_*` tools of the unreal MCP server carry these steps: `ue_python`, `ue_console`, `ue_build`, `ue_play`, `ue_screenshot`, `ue_log`. The engine's own toolsets press buttons and read focus (`reference/toolsets.md`).

## The numbers that decide most screens

Sources and the rest are in `reference/numbers.md`.

- A UMG font size is in points. 24 in the designer is 32 pixels at scale 1 [source].
- Body text at 1080p: 26 px on a console, 18 px on PC, and a setting that scales it up to 200 % [docs].
- Contrast: 4.5 to 1 for body text, 3 to 1 for large text [docs], measured on the pixels behind the text.
- Subtitles: two lines at most, 5/6 s to 7 s per event [docs], about 42 characters a line and 20 characters a second [practice].
- No more than three flashes a second [docs].
- Leave 30 to 40 % more room than the English text needs [practice].

## Mistakes and how to notice them

- **Points taken for pixels.** The designer shows 24, the screen shows 32. Measure a capture.
- **Property bindings.** The Bind menu next to a property polls every frame. Push the value from an event instead.
- **Stale text.** A label set once in a construct event does not follow the data. Read the state on construct, then listen.
- **Callbacks that fire twice.** A delegate bound in `NativeConstruct` and not removed in `NativeDestruct`.
- **Input bleed on close.** The key that closes a menu also acts in the world. Close the pause screen with its own key and check the world. Fix the routing per screen; a timing guard only hides it.
- **Two owners of the input mode.** `SetInputMode` calls next to CommonUI screens fight. Pick one.
- **Closing a CommonUI screen with `RemoveFromParent`.** The router can keep its input mode and the game stays dead. Use `DeactivateWidget` [source, the engine's debugging playbook].
- **Prompts that ignore the device.** A prompt written as text shows the keyboard key on a pad. Switch the device during a prompt and look.
- **Focus lost after a dialog.** The pad has nothing to press. Close every dialog with the pad alone.
- **Colour-only state.** A red bar and a green bar look the same to some players. Add a shape or a word.
- **Shake, flash or glitch with no off switch.** Give each one an option, and test with the option off.
- **Canvas text missed by the tools.** The UMG and Slate tools see widgets, not canvas drawing. Test a canvas HUD with pictures and the log.
- **Global invalidation left on** after a test. It is off by default [source].

## Checklist

- [ ] Every Widget Blueprint compiles, and each `BindWidget` name exists with the right class (machine: `GetBindWidgetRequirements`, `CompileWidgetBlueprint`).
- [ ] Text sizes meet the floor in pixels at the target resolution (machine: points x 4/3 x UI scale).
- [ ] Contrast of body text is at least 4.5 to 1 on three scenes (machine: a script over the captures).
- [ ] The longest string in the longest language is whole at the smallest size (picture).
- [ ] No state is shown by colour alone (picture).
- [ ] Every screen works with a pad only and with a mouse only. Focus is always visible. Back works everywhere (walk-through with real presses).
- [ ] Prompts change when the device changes.
- [ ] Subtitles keep to the limits (machine: check the table of lines).
- [ ] No more than three flashes a second (machine: count brightness changes over one second).
- [ ] Options exist for text and subtitle size, subtitle background, shake and flashes.
- [ ] No property bindings, no Tick without a reason, and closed things are Collapsed or removed.
- [ ] In a multiplayer test with two clients, each client sees only its own HUD.
- [ ] The report says what was not checked. A still picture is not a test of motion or feel.
