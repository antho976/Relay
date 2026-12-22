# MVVM: viewmodels and bindings

With the "UMG Viewmodel" plugin (`ModelViewViewModel`) a widget reads fields from a viewmodel and updates when a field notifies. No polling. It is **beta** and off by default in 5.9 [source, `ModelViewViewModel.uplugin`]. Use it for data-heavy screens: inventory, stats, settings. For a small HUD, a delegate into the widget is simpler.

Modules: `ModelViewViewModel` and `FieldNotification`.

## A viewmodel

```cpp
// HealthViewModel.h
#pragma once
#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "HealthViewModel.generated.h"

UCLASS(BlueprintType)
class MYGAME_API UHealthViewModel : public UMVVMViewModelBase
{
    GENERATED_BODY()
public:
    void SetCurrentHealth(float NewValue)
    {
        if (UE_MVVM_SET_PROPERTY_VALUE(CurrentHealth, NewValue))
        {
            UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetHealthPercent);
        }
    }
    float GetCurrentHealth() const { return CurrentHealth; }

    void SetMaxHealth(float NewValue)
    {
        if (UE_MVVM_SET_PROPERTY_VALUE(MaxHealth, NewValue))
        {
            UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetHealthPercent);
        }
    }
    float GetMaxHealth() const { return MaxHealth; }

    UFUNCTION(BlueprintPure, FieldNotify)
    float GetHealthPercent() const { return MaxHealth > 0.f ? CurrentHealth / MaxHealth : 0.f; }

private:
    UPROPERTY(BlueprintReadWrite, FieldNotify, Setter, Getter, meta = (AllowPrivateAccess))
    float CurrentHealth = 0.f;

    UPROPERTY(BlueprintReadWrite, FieldNotify, Setter, Getter, meta = (AllowPrivateAccess))
    float MaxHealth = 100.f;
};
```

- `Setter` and `Getter` without a name expect functions called exactly `Set<Property>` and `Get<Property>`.
- `UE_MVVM_SET_PROPERTY_VALUE` compares, assigns, broadcasts, and returns true on a change. The `_INLINE` form is for bitfields and other members that cannot be passed by reference [source, `MVVMViewModelBase.h`].
- A derived getter does not notify by itself. Broadcast it whenever one of its inputs changes.
- The Blueprint nodes `K2_SetPropertyValue` and `K2_BroadcastFieldValueChanged` are deprecated since 5.3.

## Where the viewmodel comes from

Each viewmodel on a Widget Blueprint has a creation type [source, `MVVMBlueprintViewModelContext.h`]:

| Type | Use |
|---|---|
| Create Instance | The widget makes its own. Simple, but somebody must feed that instance |
| Manual | Code sets it later. Empty until then |
| Global Viewmodel Collection | One shared object, fetched by name from the game instance |
| Property Path | Found through a function or property, such as one on the owning player |
| Resolver | An object of yours decides |
| Context | Taken from a context provider, or set by hand |

Setting it from C++:

```cpp
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"

if (UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(HealthWidget))
{
    View->SetViewModel(TEXT("HealthViewModel"), HealthViewModel);   // the name in the Widget Blueprint
}
```

- It returns false when the name is wrong or the viewmodel may not be set. Check it.
- Set it after the widget is initialized. Before that there is no view.
- `UMVVMSubsystem::SetViewModelByNameOnAllViews(Widget, Name, ViewModel)` is the static form. From Blueprint, `UMVVMBlueprintLibrary::SetViewModelByClass`.
- The shared collection is `GameInstance->GetSubsystem<UMVVMGameSubsystem>()->GetViewModelCollection()`, with `AddViewModelInstance`. `UMVVMSubsystem::GetGlobalViewModelCollection` is deprecated [source]. Add the instance before the widget that reads it is created.

## Binding, in order of preference

This order is from the engine's own instructions for agents [source, MVVMToolset `widget_binding.py`]:

1. **Plain binding.** A field to a widget property, one way or two way.
2. **Conversion function** for a type change, formatting, a cast or a condition.
3. **Viewmodel extension** for collections: each entry widget gets its own viewmodel. The steps:
   - The entry of a list view must implement `IUserObjectListEntry`.
   - Create the extension, then bind the array to `BP_SetListItems` of the list view. For a panel, compile first, then bind to `<Panel>_Viewmodel_Extension.BP_SetItems`.
   - Every item must be a different object. The same object twice is a fatal error.
   - An entry gets its viewmodel only if it has a view: at least one binding, or `bCreateViewWithoutBindings` in its view config.
4. **Event binding**, from widget to viewmodel: a click calls a viewmodel function. It cannot pass the event's own parameters. To send the text of a box, bind an argument to the box's `Text` property.
5. **Blueprint graph.** Last. The MVVM tools cannot see it, and it goes stale silently.

**Conversion functions** live on the Widget Blueprint. They must be Pure and Const, with at least one input and exactly one return value. The first input has the declared type of the source field. Compile before you look for it in the list. Use a function library only for a conversion several widgets share.

**The path rule.** Every field on a path, down to the last, must be `FieldNotify`. Each step is resolved on the *declared* type: if `Field` exists only on a subclass of the type of `Child`, the path `VM.Child.Field` does not resolve. Bind `VM.Child` and cast in a conversion function.

In the editor the panels are Window, Viewmodels and Window, View Bindings. For an agent, `MVVMToolset` does all of it (`toolsets.md`).

## When a value does not show

1. Compile the Widget Blueprint and read `ue_log` for `Error` and `Warning`.
2. Is it the same instance? A Create Instance viewmodel is not the one your code feeds.
3. Is every field on the path `FieldNotify`, and is a derived getter broadcast?
4. Was a Manual viewmodel set on a widget that already had its view?
5. Does the value change through the setter? Writing the member directly notifies nobody.

Beta means the API can change between versions. Without the plugin, do the same by hand: the model has a multicast delegate, and the widget listens (`cpp-widgets.md`).
