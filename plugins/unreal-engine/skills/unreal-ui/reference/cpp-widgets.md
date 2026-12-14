# C++ widgets: bases, bindings, lists, HUDs and world-space UI

Names were checked against the Unreal Engine 5.9 source. The samples were not compiled. Replace `MYGAME_API` with your module's macro.

```csharp
PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "UMG" });
PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
// CommonUI screens: "CommonUI", "CommonInput"                (commonui.md)
// MVVM:             "ModelViewViewModel", "FieldNotification" (mvvm.md)
```

Enable the plugin in the `.uproject` before you add its module.

## A base widget with bound children

```cpp
// HealthBarWidget.h
#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HealthBarWidget.generated.h"

class UMyHealthComponent;
class UProgressBar;
class UTextBlock;
class UWidgetAnimation;

UCLASS(Abstract, meta = (DisableNativeTick))
class MYGAME_API UHealthBarWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category = "HUD")
    void SetHealth(float Current, float Max);

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UProgressBar> HealthBar;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HealthText;
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional)) TObjectPtr<UWidgetAnimation> DamageFlash;

private:
    UFUNCTION() void HandlePawnChanged(APawn* OldPawn, APawn* NewPawn);
    UFUNCTION() void HandleHealthChanged(float NewHealth, float NewMax);
    void ListenTo(APawn* Pawn);

    TWeakObjectPtr<UMyHealthComponent> Health;
    float LastHealth = -1.f;
};
```

```cpp
// HealthBarWidget.cpp
#include "HealthBarWidget.h"
#include "Animation/WidgetAnimation.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "MyHealthComponent.h"   // yours, with a dynamic multicast OnHealthChanged(float, float)

#define LOCTEXT_NAMESPACE "HealthBar"

void UHealthBarWidget::NativeConstruct()
{
    Super::NativeConstruct();
    if (APlayerController* PC = GetOwningPlayer())
    {
        PC->OnPossessedPawnChanged.AddUniqueDynamic(this, &UHealthBarWidget::HandlePawnChanged);
    }
    ListenTo(GetOwningPlayerPawn());
}

void UHealthBarWidget::NativeDestruct()
{
    if (APlayerController* PC = GetOwningPlayer())
    {
        PC->OnPossessedPawnChanged.RemoveDynamic(this, &UHealthBarWidget::HandlePawnChanged);
    }
    ListenTo(nullptr);
    Super::NativeDestruct();
}

void UHealthBarWidget::HandlePawnChanged(APawn* OldPawn, APawn* NewPawn) { ListenTo(NewPawn); }
void UHealthBarWidget::HandleHealthChanged(float NewHealth, float NewMax) { SetHealth(NewHealth, NewMax); }

void UHealthBarWidget::ListenTo(APawn* Pawn)
{
    if (UMyHealthComponent* Old = Health.Get())
    {
        Old->OnHealthChanged.RemoveDynamic(this, &UHealthBarWidget::HandleHealthChanged);
    }
    Health = Pawn ? Pawn->FindComponentByClass<UMyHealthComponent>() : nullptr;
    LastHealth = -1.f;
    if (UMyHealthComponent* New = Health.Get())
    {
        New->OnHealthChanged.AddUniqueDynamic(this, &UHealthBarWidget::HandleHealthChanged);
        SetHealth(New->GetHealth(), New->GetMaxHealth());   // the state now, not only the next change
    }
}

void UHealthBarWidget::SetHealth(float Current, float Max)
{
    HealthBar->SetPercent(Max > 0.f ? Current / Max : 0.f);

    FFormatNamedArguments Args;
    Args.Add(TEXT("Current"), FText::AsNumber(FMath::CeilToInt(Current)));
    Args.Add(TEXT("Max"), FText::AsNumber(FMath::CeilToInt(Max)));
    HealthText->SetText(FText::Format(LOCTEXT("HealthFmt", "{Current} / {Max}"), Args));

    if (DamageFlash && LastHealth >= 0.f && Current < LastHealth)
    {
        PlayAnimation(DamageFlash);
    }
    LastHealth = Current;
}

#undef LOCTEXT_NAMESPACE
```

A handler of a dynamic delegate must be a `UFUNCTION`. With the Gameplay Ability System, use `GetGameplayAttributeValueChangeDelegate(Attribute)` instead (`unreal-gas`).

## Binding keys

| Meta | Meaning |
|---|---|
| `BindWidget` | A widget with this exact name and class (or a subclass) must exist in the Widget Blueprint |
| `BindWidgetOptional` | May be missing. Null-check it |
| `BindWidgetAnim` | An animation with this name must exist |
| `BindWidgetAnimOptional` | An animation that may be missing |

- The compile error reads `A required widget binding "X" of type ... was not found.` On a blueprint that was only just created it is a warning, not an error [source, `WidgetBlueprintCompiler.cpp`]. Compile once more before you trust it.
- Both animation keys need `Transient` on the property. Without it the compile fails with `uses BindWidgetAnim, but isn't Transient!` [source].
- Bound fields are null in the constructor and valid from `NativeOnInitialized` on.
- Declare the most general type you need (`UPanelWidget`, not `UVerticalBox`), so the panel can be swapped.
- Expose them `BlueprintReadOnly` at most.

## Lifecycle

| Override | When | Use it for |
|---|---|---|
| `NativeOnInitialized()` | Once per instance, after the tree exists | Button delegates, one-time setup |
| `NativePreConstruct()` | Also in the designer, on every change | Preview of styles and text. No gameplay reads |
| `NativeConstruct()` | Each time it is added to a viewport or parent | Subscribe, and read the current state |
| `NativeDestruct()` | Each time it is removed | Undo everything from `NativeConstruct` |
| `NativeTick(Geometry, DeltaTime)` | Every frame | Only for things that change every frame, such as a compass |

Call `Super::` first, and last in `NativeDestruct`. `meta = (DisableNativeTick)` on the class turns the native tick off [source]. The CommonUI bases already have it.

## Widget animations from C++

- `PlayAnimation`, `PlayAnimationForward`, `PlayAnimationReverse`, `StopAnimation`, `IsAnimationPlaying` [source, `UserWidget.h`].
- The end: `BindToAnimationFinished(Animation, Delegate)` with an `FWidgetAnimationDynamicEvent`, or override `OnAnimationFinished_Implementation(const UWidgetAnimation*)`.
- Closing: play the outro, then remove the widget when it finishes. A CommonUI stack has its own transition, so do not do both.
- Animate render transform and opacity, not size or padding. A render transform is applied after layout: the widget's size and its neighbours do not change. It still costs something inside a cached region (`performance.md`).
- Widget animations run on Slate's clock and keep playing while the game is paused [source, `UMGSequenceTickManager.cpp`].

## Lists

```cpp
// InventoryEntryWidget.h
#pragma once
#include "CoreMinimal.h"
#include "Blueprint/IUserObjectListEntry.h"
#include "Blueprint/UserWidget.h"
#include "InventoryEntryWidget.generated.h"

class UImage;
class UTextBlock;

UCLASS(Abstract)
class MYGAME_API UInventoryEntryWidget : public UUserWidget, public IUserObjectListEntry
{
    GENERATED_BODY()
protected:
    virtual void NativeOnListItemObjectSet(UObject* ListItemObject) override;   // on every use and reuse
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> IconImage;
};
```

- The list's **Entry Widget Class** must implement this interface. A Widget Blueprint parented to the class does.
- Call `IUserObjectListEntry::NativeOnListItemObjectSet(ListItemObject)` in the override, so the Blueprint event still fires.
- Entries are pooled. Reset every field, also the icon of an item that has none. Keep no item state in the entry.
- Items are `UObject`s. Feed them with `SetListItems`, `AddItem` or `AddItemAt`, and keep them in a `UPROPERTY` array of their owner.
- `UImage::SetBrushFromSoftTexture` loads the texture asynchronously [source, `Image.cpp`]. The old picture stays until it arrives, so clear it first.
- Entries outside the view do not exist. Scroll one into view before you focus it [source].

## Layout

| Panel | Use | Avoid |
|---|---|---|
| Canvas Panel | Root of a full screen that needs anchored corners | Nesting; inside list entries or buttons |
| Overlay | Layers in one rectangle | Pixel offsets for everything |
| Horizontal / Vertical Box | Rows and columns, with Fill ratios | Deep nesting to fake a grid |
| Grid / Uniform Grid | Small fixed tables | Large dynamic grids (use a Tile View) |
| Wrap Box | Tags and chips of different widths | Long lists |
| Size Box | Fixed or min/max size | Wrapping everything by habit |
| Scale Box | Logos, fixed-art panels | Text (it scales unevenly) |
| Scroll Box | Short scrollable lists | Hundreds of children |
| List / Tile / Tree View | Data-driven lists | Adding entries by hand in a loop |

- **Anchors** are the first cause of a HUD that breaks at another resolution. In a Canvas Panel, anchor each element to the corner or edge it belongs to. Offsets are relative to that anchor.
- **Scale.** The default rule is Shortest Side, with 1080 px as 1.0 (Project Settings, Engine, User Interface) [source, `BaseEngine.ini`]. Design at 1920 by 1080, not at 4K. Check 1280x720, 3840x2160 and an ultrawide size.
- **Safe zone.** Wrap the root content in a Safe Zone widget (`recipes.md`).

## HUD ownership

```cpp
// MyPlayerController.h: UPROPERTY(EditDefaultsOnly) TSubclassOf<UUserWidget> HUDClass;
//                       UPROPERTY(Transient)        TObjectPtr<UUserWidget> HUDWidget;
void AMyPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (IsLocalController() && HUDClass)
    {
        HUDWidget = CreateWidget<UUserWidget>(this, HUDClass);
        HUDWidget->AddToPlayerScreen(0);   // AddToViewport covers the whole window in split screen
    }
}
```

- Only the owning client makes widgets. A widget made on a server or for a remote controller is invisible or an error.
- Keep the `UPROPERTY` pointer, so you can remove or reuse the widget. Remove it in `EndPlay`.
- Creating a big menu is slow. Create it once and add it again, or let a CommonUI stack pool it.
- Hard references from the HUD to item textures load all of them with the HUD. Use `TSoftObjectPtr`.

## World-space UI

```cpp
#include "Components/WidgetComponent.h"

// Character constructor. Header: UPROPERTY(VisibleAnywhere) TObjectPtr<UWidgetComponent> Nameplate;
Nameplate = CreateDefaultSubobject<UWidgetComponent>(TEXT("Nameplate"));
Nameplate->SetupAttachment(GetRootComponent());
Nameplate->SetRelativeLocation(FVector(0.f, 0.f, 110.f));
Nameplate->SetWidgetSpace(EWidgetSpace::Screen);
Nameplate->SetDrawAtDesiredSize(true);
Nameplate->SetCollisionEnabled(ECollisionEnabled::NoCollision);

// BeginPlay
if (UNameplateWidget* Tag = Cast<UNameplateWidget>(Nameplate->GetUserWidgetObject()))
{
    Tag->SetDisplayName(DisplayName);
}
```

- Set the Widget Class in the Blueprint defaults, or with `SetWidgetClass`.
- `Screen` draws on top at the projected place: cheap and always readable. `World` draws to a render target on a quad: perspective and occlusion, and one render target per component.
- In `World` space set `SetDrawSize`, `SetPivot` and `SetTwoSided`. For a panel that rarely changes, slow it with `SetRedrawTime`, or use `SetManuallyRedraw(true)` and `RequestRedraw()` [source].
- A dedicated server creates no widget, so `GetUserWidgetObject()` is null there [source]. Always check it.
- Hide name tags by distance and for the player's own pawn.
- To click or point at a world widget, put a `UWidgetInteractionComponent` on the player.
