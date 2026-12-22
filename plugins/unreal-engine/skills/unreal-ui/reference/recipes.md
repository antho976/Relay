# Recipes for single features

CommonUI setup and screens are in `commonui.md`, remapping and toggles in `menus-and-settings.md`, viewmodels in `mvvm.md`.

## 1. A prompt that follows the device

With CommonUI, put a `UCommonActionWidget` in the prompt and give it the action. It finds the icon for the current device and changes by itself.

When you must find the key yourself:

```cpp
#include "CommonInputSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"

FKey FindPromptKey(const ULocalPlayer* Player, const UInputAction* Action)
{
    const UCommonInputSubsystem* Device = UCommonInputSubsystem::Get(Player);
    const UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player);
    if (!Device || !Input || !Action)
    {
        return EKeys::Invalid;
    }
    const bool bPad = Device->GetCurrentInputType() == ECommonInputType::Gamepad;
    for (const FKey& Key : Input->QueryKeysMappedToAction(Action))
    {
        if (Key.IsGamepadKey() == bPad)
        {
            return Key;
        }
    }
    return EKeys::Invalid;
}
```

- `QueryKeysMappedToAction` only sees the mapping contexts that are active now [source].
- Run it again on `OnInputMethodChangedNative` and after a remap, not every frame.
- Never write `[E]` into a text.

## 2. Drawing text on the canvas at the right size

For a debug HUD or one drawn in code alone. Lay out on a page 1080 units high and put all drawing behind one helper.

```cpp
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"

// Positions and sizes in pixels of a 1080-high screen.
void DrawLabel(UCanvas* Canvas, const UFont* Font, const FText& Text, FVector2D Position, float PixelSize, FLinearColor Color)
{
    const float Scale = Canvas->SizeY / 1080.f;
    const FSlateFontInfo Info(Font, PixelSize * Scale * 0.75f);   // points = pixels x 72 / 96
    FCanvasTextItem Item(Position * Scale, Text, Info, Color);
    Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.7f));
    Canvas->DrawItem(Item);
}
```

- The font must be a runtime font asset, not an offline one.
- Add `Slate` and `SlateCore` to the module.
- The canvas has its own scale, from the OS scale of the window. It is not the UMG scale rule [source, `CanvasItem.cpp`, `GameViewportClient.cpp`]. Test at 100 % and 125 % OS scale.

## 3. Marks over things in the world

`UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, WorldLocation, ScreenPosition, bPlayerViewportRelative)` gives a position that is already divided by the UI scale. `PC->ProjectWorldLocationToScreen` gives raw pixels: divide by `UWidgetLayoutLibrary::GetViewportScale`. Both return false for a point behind the camera, so hide the mark or clamp it to the edge. Move the mark with its render translation, and make it volatile.

## 4. Colour-vision modes

```cpp
#include "Blueprint/WidgetBlueprintLibrary.h"

// For the player: correct the picture
UWidgetBlueprintLibrary::SetColorVisionDeficiencyType(EColorVisionDeficiency::Deuteranope, 1.f, true, false);
// For you: simulate, to test the UI
UWidgetBlueprintLibrary::SetColorVisionDeficiencyType(EColorVisionDeficiency::Deuteranope, 1.f, false, false);
```

- The arguments are type, severity (0 to 1, stored in ten steps), correct, and show the correction with the deficiency. Types: `NormalVision`, `Deuteranope`, `Protanope`, `Tritanope`.
- It is a pass over the finished window, so the 3D picture changes too. It does not run on iOS and Android [source, `SlateRHIRenderingPolicy.cpp`].
- It does not replace a shape or a word next to the colour.

`Slate.Contrast` (default 1) changes the contrast of the UI [source]. Look at every screen before you offer it as an option.

## 5. Safe area

```text
r.DebugSafeZone.TitleRatio 0.9
r.DebugSafeZone.Mode 1
```

Mode is 0 or 1. The ratio is 1.0 by default, which shows nothing. Root content in a **Safe Zone** widget moves in; content outside it does not. Use one Safe Zone, at the root.

## 6. Subtitle timing

```cpp
// The voice length plus a short silence, kept inside the limits for one event
const float Shown = FMath::Clamp(VoiceSeconds + 0.5f, 5.f / 6.f, 7.f);
```

- Split a line that is longer than 7 s or two rows at a sentence or a clause. Give each part its share of the time by its number of characters.
- Speaker name on the first event of a new speaker, and again after a pause.
- Read size and background from the settings when a line starts.

## 7. Hit feedback without a flash

An arc or arrow at the bearing of the hit says more than a red wash. If the screen pulses, keep it to three changes of brightness a second or fewer, and slow. Give it an off switch.

## 8. Captures

- `Shot showui filename=Pause_1080` takes the viewport with the UI. Without `showui` the widgets are missing [source, `GameViewportClient.cpp`].
- `HighResShot 2560x1440` or `HighResShot 2` renders the scene again at that size. Do not use it to judge UI scale. Set the window size instead.
- `ue_screenshot` for the viewport, `Screenshot` of the Slate inspector for one element.
- Designer view without playing: `ExportWidgetPreviewToPNG`.
- Contrast: read the PNG in Python, sample the pixels around each glyph, report the lowest ratio and not the average.

## 9. Screens in the world

- Interactive, or with focus: a `UWidgetComponent` in `World` space (`cpp-widgets.md`).
- Only to look at: draw to a render target, show it through a material parameter on the mesh, and redraw it when the content changes. `UKismetRenderingLibrary::CreateRenderTarget2D` and `BeginDrawCanvasToRenderTarget` with `EndDrawCanvasToRenderTarget`.
- Several screens that show the same thing share one target.
- Give the target the pixels its text needs at the nearest distance, and judge it in a capture from the real camera. Temporal upscaling and motion blur soften small text.
