# Story state: flags, counters, events (C++)

What the game remembers about the story. One `UGameInstanceSubsystem` owns it: it outlives level loads and is saved. The dialogue and
quest code in this folder uses it. Signatures read in 5.9, not compiled there.

```cpp
// StoryStateSubsystem.h   Build.cs: "Core","CoreUObject","Engine","GameplayTags"
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/SaveGame.h"
#include "GameplayTagContainer.h"
#include "StoryStateSubsystem.generated.h"

USTRUCT(BlueprintType)
struct FStoryCondition
{
	GENERATED_BODY()
	/** Every one of these flags must be set. Empty = no requirement. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story") FGameplayTagContainer RequiredFlags;
	/** None of these flags may be set. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story") FGameplayTagContainer BlockedFlags;
};

UCLASS()
class MYGAME_API UStorySaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() int32 Version = 1;
	UPROPERTY() FGameplayTagContainer Flags;
	UPROPERTY() TMap<FGameplayTag, int32> Counters;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStoryFlagChanged, FGameplayTag, Flag, bool, bIsSet);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStoryEvent, FGameplayTag, Event, int32, Count);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStoryReloaded);

UCLASS()
class MYGAME_API UStoryStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable, Category = "Story") void SetFlag(FGameplayTag Flag);
	UFUNCTION(BlueprintCallable, Category = "Story") void ClearFlag(FGameplayTag Flag);
	UFUNCTION(BlueprintCallable, Category = "Story") void ApplyFlags(const FGameplayTagContainer& FlagsToSet);
	UFUNCTION(BlueprintPure, Category = "Story") bool HasFlag(FGameplayTag Flag) const { return Flags.HasTagExact(Flag); }
	UFUNCTION(BlueprintPure, Category = "Story") bool MeetsCondition(const FStoryCondition& Condition) const;

	UFUNCTION(BlueprintCallable, Category = "Story") int32 AddToCounter(FGameplayTag Counter, int32 Delta = 1);
	UFUNCTION(BlueprintPure, Category = "Story") int32 GetCounter(FGameplayTag Counter) const;

	/** Something story-relevant happened (kill, pickup, dialogue beat). Quests listen to OnStoryEvent. */
	UFUNCTION(BlueprintCallable, Category = "Story") void SendStoryEvent(FGameplayTag Event, int32 Count = 1);

	UFUNCTION(BlueprintCallable, Category = "Story|Save") bool SaveToSlot(const FString& SlotName, int32 UserIndex = 0);
	UFUNCTION(BlueprintCallable, Category = "Story|Save") bool LoadFromSlot(const FString& SlotName, int32 UserIndex = 0);
	UFUNCTION(BlueprintCallable, Category = "Story") void ResetStory();

	/** For games with one combined save object: copy state in and out of it. */
	void WriteTo(UStorySaveGame& Save) const;
	void ReadFrom(const UStorySaveGame& Save);

	UPROPERTY(BlueprintAssignable, Category = "Story") FOnStoryFlagChanged OnFlagChanged;
	UPROPERTY(BlueprintAssignable, Category = "Story") FOnStoryEvent OnStoryEvent;
	UPROPERTY(BlueprintAssignable, Category = "Story") FOnStoryReloaded OnStoryReloaded;

private:
	UPROPERTY() FGameplayTagContainer Flags;
	UPROPERTY() TMap<FGameplayTag, int32> Counters;
};
```

```cpp
// StoryStateSubsystem.cpp
#include "StoryStateSubsystem.h"
#include "Kismet/GameplayStatics.h"

void UStoryStateSubsystem::SetFlag(FGameplayTag Flag)
{
	if (Flag.IsValid() && !Flags.HasTagExact(Flag))
	{
		Flags.AddTag(Flag);
		OnFlagChanged.Broadcast(Flag, true);
	}
}

void UStoryStateSubsystem::ClearFlag(FGameplayTag Flag)
{
	if (Flags.RemoveTag(Flag)) { OnFlagChanged.Broadcast(Flag, false); }
}

void UStoryStateSubsystem::ApplyFlags(const FGameplayTagContainer& FlagsToSet)
{
	for (const FGameplayTag& Tag : FlagsToSet) { SetFlag(Tag); }
}

bool UStoryStateSubsystem::MeetsCondition(const FStoryCondition& Condition) const
{
	// HasAllExact(empty) == true, HasAnyExact(empty) == false, so empty conditions pass.
	return Flags.HasAllExact(Condition.RequiredFlags) && !Flags.HasAnyExact(Condition.BlockedFlags);
}

int32 UStoryStateSubsystem::AddToCounter(FGameplayTag Counter, int32 Delta)
{
	int32& Value = Counters.FindOrAdd(Counter);
	Value += Delta;
	return Value;
}

int32 UStoryStateSubsystem::GetCounter(FGameplayTag Counter) const
{
	const int32* Value = Counters.Find(Counter);
	return Value ? *Value : 0;
}

void UStoryStateSubsystem::SendStoryEvent(FGameplayTag Event, int32 Count)
{
	if (Event.IsValid()) { OnStoryEvent.Broadcast(Event, Count); }
}

void UStoryStateSubsystem::WriteTo(UStorySaveGame& Save) const
{
	Save.Flags = Flags;
	Save.Counters = Counters;
}

void UStoryStateSubsystem::ReadFrom(const UStorySaveGame& Save)
{
	Flags = Save.Flags;
	Counters = Save.Counters;
	OnStoryReloaded.Broadcast();
}

bool UStoryStateSubsystem::SaveToSlot(const FString& SlotName, int32 UserIndex)
{
	UStorySaveGame* Save = Cast<UStorySaveGame>(UGameplayStatics::CreateSaveGameObject(UStorySaveGame::StaticClass()));
	if (!Save) { return false; }
	WriteTo(*Save);
	return UGameplayStatics::SaveGameToSlot(Save, SlotName, UserIndex);
}

bool UStoryStateSubsystem::LoadFromSlot(const FString& SlotName, int32 UserIndex)
{
	if (!UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex)) { return false; }
	if (const UStorySaveGame* Save = Cast<UStorySaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex)))
	{
		ReadFrom(*Save);
		return true;
	}
	return false;
}

void UStoryStateSubsystem::ResetStory()
{
	Flags.Reset();
	Counters.Reset();
	OnStoryReloaded.Broadcast();
}
```

Rules
- `HasTagExact`, not `HasTag`: with `HasTag` the flag `Story.Choice.SparedWarden` makes a check for `Story.Choice` true.
- **Never rename or delete a tag that has been in a save.** The flag is lost on loading, with one line in the log. Rename with a redirect in
  `DefaultGameplayTags.ini`, `[/Script/GameplayTags.GameplayTagsSettings]`:
  `+GameplayTagRedirects=(OldTagName="Old.Tag",NewTagName="New.Tag")`. `GameplayTagsToolset.RenameTag` writes one (ask the person first), and
  `FindReferencersByTag` shows who uses a tag. [source]
- Flags and quests go into the **same** save object, or they disagree after a crash. `AsyncSaveGameToSlot` avoids the hitch.
- Online, the server decides. This subsystem is local to each machine: replicate what clients need through the GameState.
