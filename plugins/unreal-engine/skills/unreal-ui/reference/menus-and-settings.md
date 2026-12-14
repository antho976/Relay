# Menus, pause and settings

Input routing for the screens is in `commonui.md`. Sizes and contrast are in `numbers.md`.

## Menu flow

- **Main menu.** Its own small map, with a game mode whose controller shows the menu. Play opens the play map.
- **Pause.** A screen on the menu stack. `UGameplayStatics::SetGamePaused(this, true)` in `NativeOnActivated`, and false in `NativeOnDeactivated`, so the pause and the menu cannot drift apart. UI and widget animations keep running while paused. Timers and latent actions of paused actors stop.
- **Settings.** The screen edits a copy. Apply writes it, Back discards it.
- **Risky changes.** A new resolution or window mode goes back by itself unless the player confirms within some seconds.

## The engine's settings

```cpp
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"

UGameUserSettings* S = UGameUserSettings::GetGameUserSettings();

TArray<FIntPoint> Resolutions;
UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);

S->SetFullscreenMode(EWindowMode::WindowedFullscreen);   // Fullscreen, WindowedFullscreen, Windowed
S->SetScreenResolution(ChosenResolution);
S->SetVSyncEnabled(bVSync);
S->SetFrameRateLimit(FrameCap);             // 0 = no limit
S->SetOverallScalabilityLevel(Quality);     // 0 low, 1 medium, 2 high, 3 epic, 4 cinematic
S->ApplySettings(false);                    // applies everything and saves
```

Checked in `GameUserSettings.h` and `.cpp` [source]:

- `ConfirmVideoMode()` stores the current mode as the good one.
- `RevertVideoMode()` only puts the last confirmed values back into the object. Call `ApplySettings(false)` after it, or the screen does not change.
- Auto-detect: `RunHardwareBenchmark()`, then `ApplyHardwareBenchmarkResults()`.
- `SaveSettings()` saves without applying. After `ApplySettings` it is not needed.

## Your own settings

```cpp
// MyGameUserSettings.h
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "MyGameUserSettings.generated.h"

UCLASS(config = GameUserSettings, configdonotcheckdefaults)
class MYGAME_API UMyGameUserSettings : public UGameUserSettings
{
    GENERATED_BODY()
public:
    static UMyGameUserSettings* Get() { return Cast<UMyGameUserSettings>(UGameUserSettings::GetGameUserSettings()); }

    virtual void SetToDefaults() override
    {
        Super::SetToDefaults();
        bSubtitlesEnabled = true; TextScale = 1.f; MouseSensitivity = 1.f;
    }

    UPROPERTY(Config, BlueprintReadWrite, Category = "Accessibility") bool  bSubtitlesEnabled = true;
    UPROPERTY(Config, BlueprintReadWrite, Category = "Accessibility") float TextScale = 1.f;
    UPROPERTY(Config, BlueprintReadWrite, Category = "Controls")      float MouseSensitivity = 1.f;
};
```

```ini
; Config/DefaultEngine.ini
[/Script/Engine.Engine]
GameUserSettingsClassName=/Script/MyGame.MyGameUserSettings
```

The values are saved per user in `Saved/Config/<Platform>/GameUserSettings.ini`. Do not commit that file. A value takes effect where the game reads it, so read it there and not once at start.

There is no engine-wide text size option. Multiply in one central style, or scale the root of each screen, and test the whole UI at 150 %.

## What to expose

- Subtitles: on by default, size, background, speaker names.
- Text or HUD scale.
- Screen shake, flashes and glitch effects, each with an off switch.
- Colour-vision mode, next to shapes or words (`recipes.md`).
- Remapping, and a toggle instead of every hold.
- More time for a timed prompt, or no timer.

## Remapping

Enhanced Input stores remapped keys in `UEnhancedInputUserSettings`. It is on by default (`bEnableUserSettings`) [source]. Only actions with Player Mappable Key Settings, on the action or on the mapping, can be remapped.

```cpp
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "UserSettings/EnhancedInputUserSettings.h"

UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
if (UEnhancedInputUserSettings* Keys = Input ? Input->GetUserSettings() : nullptr)
{
    Keys->RegisterInputMappingContext(GameplayContext);   // once, for every context the menu shows

    FMapPlayerKeyArgs Args;
    Args.MappingName = TEXT("Jump");                      // the name in the Player Mappable Key Settings
    Args.Slot = EPlayerMappableKeySlot::First;
    Args.NewKey = PressedKey;

    FGameplayTagContainer Failure;
    Keys->MapPlayerKey(Args, Failure);
    if (Failure.IsEmpty())
    {
        Keys->ApplySettings();
        Keys->AsyncSaveSettings();
    }
}
```

Reset: `ResetKeyProfileIdToDefault(ProfileId, Failure)` with the id from `GetActiveKeyProfileId()`. Conflicts are yours to find: `GetActiveKeyProfile()->GetMappingNamesForKey(Key, OutNames)` returns what already uses a key. `SetActiveKeyProfile(Id)` switches profiles; `SetKeyProfile` with a tag is deprecated since 5.6.

## Hold or toggle

The triggers in `InputTriggers.h` include `Down`, `Pressed`, `Released`, `Hold`, `HoldAndRelease`, `Tap`, `RepeatedTap`, `Pulse` and `ChordAction`. `Combo` is deprecated. There is no toggle trigger [source]. Bind `Pressed` and flip a flag in the character. Store the player's choice of hold or toggle, not the flag.
