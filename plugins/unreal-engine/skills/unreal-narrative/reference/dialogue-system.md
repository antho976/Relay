# Dialogue system in data (C++ sketch)

A conversation is a `UDialogueAsset` (nodes and choices). A world subsystem runs it, conditions and effects go through
`UStoryStateSubsystem` (`story-state.md`), widgets listen. Build.cs: `GameplayTags`. Signatures read in 5.9, not compiled there.

The engine has its own conversation graph, the plugin CommonConversation: still experimental in 5.9, off by default, and the engine's
`ConversationToolset` can only read it. A Data Asset can be filled by a script. Use this one. [source]

## 1. Data

```cpp
// DialogueAsset.h
#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "StoryStateSubsystem.h"          // FStoryCondition
#include "DialogueAsset.generated.h"

class USoundBase;

USTRUCT(BlueprintType)
struct FDialogueChoice
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") FText Text;
	/** Node to jump to. None ends the conversation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") FName TargetNode;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") FStoryCondition Condition;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") FGameplayTagContainer FlagsToSet;
	/** If the condition fails: show greyed out (true) or hide (false). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") bool bShowWhenLocked = false;
};

USTRUCT(BlueprintType)
struct FDialogueNode
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") FName NodeId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") FGameplayTag Speaker;   // Character.Mira
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (MultiLine = true)) FText Text;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") TSoftObjectPtr<USoundBase> Voice;
	/** Applied when this line starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") FGameplayTagContainer FlagsToSet;
	/** Optional story event sent when this line starts (quests listen). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") FGameplayTag StoryEvent;
	/** Non-empty: the player must choose. Empty: continue to NextNode. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") TArray<FDialogueChoice> Choices;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") FName NextNode;
};

USTRUCT(BlueprintType)
struct FDialogueEntry
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") FStoryCondition Condition;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") FName StartNode;
};

UCLASS(BlueprintType)
class MYGAME_API UDialogueAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	/** Checked top to bottom. The first passing entry starts the conversation (first meeting, repeat visit, post-quest...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue") TArray<FDialogueEntry> Entries;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (TitleProperty = "NodeId")) TArray<FDialogueNode> Nodes;

	const FDialogueNode* FindNode(FName NodeId) const
	{
		if (NodeId.IsNone()) { return nullptr; }
		return Nodes.FindByPredicate([NodeId](const FDialogueNode& N) { return N.NodeId == NodeId; });
	}

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
```

```cpp
// DialogueAsset.cpp
#include "DialogueAsset.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDialogueAsset::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	TSet<FName> Ids;
	auto Error = [&](const FString& Msg) { Context.AddError(FText::FromString(Msg)); Result = EDataValidationResult::Invalid; };

	for (const FDialogueNode& N : Nodes)
	{
		if (N.NodeId.IsNone()) { Error(TEXT("Node with empty NodeId")); }
		else if (Ids.Contains(N.NodeId)) { Error(FString::Printf(TEXT("Duplicate NodeId %s"), *N.NodeId.ToString())); }
		Ids.Add(N.NodeId);
	}
	auto CheckTarget = [&](FName Target, FName From)
	{
		if (!Target.IsNone() && !Ids.Contains(Target))
		{
			Error(FString::Printf(TEXT("%s points to missing node %s"), *From.ToString(), *Target.ToString()));
		}
	};
	for (const FDialogueNode& N : Nodes)
	{
		CheckTarget(N.NextNode, N.NodeId);
		for (const FDialogueChoice& C : N.Choices) { CheckTarget(C.TargetNode, N.NodeId); }
		if (N.Text.IsEmpty()) { Context.AddWarning(FText::FromString(N.NodeId.ToString() + TEXT(" has no text"))); }
	}
	if (Entries.Num() == 0) { Error(TEXT("No entries")); }
	for (const FDialogueEntry& E : Entries) { CheckTarget(E.StartNode, TEXT("Entry")); }
	return Result;
}
#endif
```

One asset per conversation. Node IDs (`Mira_Harbor_010`) are the names of the voice files and of the lines in the script. The last entry has
an empty condition as the way out.

**Fill it from the script, not by hand.** Keep the lines in a CSV or JSON file in git and write the asset from it: `DataAssetToolset.Create` and
`ObjectToolset.SetProperties` with JSON, or a small C++ import function that Python calls. By hand it is right-click > Miscellaneous > Data Asset.
Then validate: `AssetToolset.ValidateAssets`. [source, not tried]

## 2. Runner

```cpp
// DialogueSubsystem.h
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DialogueAsset.h"
#include "DialogueSubsystem.generated.h"

class UAudioComponent;

USTRUCT(BlueprintType)
struct FDialogueChoiceView
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue") int32 Index = INDEX_NONE;   // pass to Choose()
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue") FText Text;
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue") bool bAvailable = true;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDialogueNode, const FDialogueNode&, Node, const TArray<FDialogueChoiceView>&, Choices);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDialogueEnded);

UCLASS()
class MYGAME_API UDialogueSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable, Category = "Dialogue") bool StartDialogue(UDialogueAsset* Dialogue);
	/** Continue a line without choices (the player pressed "next", or the voice finished). */
	UFUNCTION(BlueprintCallable, Category = "Dialogue") void Advance();
	UFUNCTION(BlueprintCallable, Category = "Dialogue") void Choose(int32 ChoiceIndex);
	UFUNCTION(BlueprintCallable, Category = "Dialogue") void EndDialogue();
	UFUNCTION(BlueprintPure, Category = "Dialogue") bool IsInDialogue() const { return CurrentDialogue != nullptr; }

	UPROPERTY(BlueprintAssignable, Category = "Dialogue") FOnDialogueNode OnNode;
	UPROPERTY(BlueprintAssignable, Category = "Dialogue") FOnDialogueEnded OnEnded;

	/** Seconds after the voice ends before auto-advancing (0 = wait for input). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue") float AutoAdvanceDelay = 0.4f;

private:
	void EnterNode(FName NodeId);
	class UStoryStateSubsystem* GetStory() const;

	UPROPERTY() TObjectPtr<UDialogueAsset> CurrentDialogue;
	UPROPERTY() TObjectPtr<UAudioComponent> Voice;
	FName CurrentNodeId;
	FTimerHandle AutoAdvanceHandle;
};
```

```cpp
// DialogueSubsystem.cpp
#include "DialogueSubsystem.h"
#include "StoryStateSubsystem.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

UStoryStateSubsystem* UDialogueSubsystem::GetStory() const
{
	const UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UStoryStateSubsystem>() : nullptr;
}

bool UDialogueSubsystem::StartDialogue(UDialogueAsset* Dialogue)
{
	if (!Dialogue || IsInDialogue()) { return false; }
	const UStoryStateSubsystem* Story = GetStory();
	for (const FDialogueEntry& Entry : Dialogue->Entries)
	{
		if (!Story || Story->MeetsCondition(Entry.Condition))
		{
			CurrentDialogue = Dialogue;
			EnterNode(Entry.StartNode);
			return true;
		}
	}
	return false;
}

void UDialogueSubsystem::EnterNode(FName NodeId)
{
	GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceHandle);
	if (Voice) { Voice->Stop(); Voice = nullptr; }

	const FDialogueNode* Node = CurrentDialogue ? CurrentDialogue->FindNode(NodeId) : nullptr;
	if (!Node) { EndDialogue(); return; }
	CurrentNodeId = NodeId;

	UStoryStateSubsystem* Story = GetStory();
	if (Story)
	{
		Story->ApplyFlags(Node->FlagsToSet);
		Story->SendStoryEvent(Node->StoryEvent);          // ignored if the tag is invalid
	}

	TArray<FDialogueChoiceView> Views;
	for (int32 i = 0; i < Node->Choices.Num(); ++i)
	{
		const FDialogueChoice& C = Node->Choices[i];
		const bool bOk = !Story || Story->MeetsCondition(C.Condition);
		if (!bOk && !C.bShowWhenLocked) { continue; }
		FDialogueChoiceView& View = Views.AddDefaulted_GetRef();
		View.Index = i; View.Text = C.Text; View.bAvailable = bOk;
	}

	// Synchronous load keeps the sketch short. For production, preload the conversation's VO
	// with UAssetManager::GetStreamableManager().RequestAsyncLoad when the player approaches the speaker.
	if (USoundBase* Sound = Node->Voice.LoadSynchronous())
	{
		Voice = UGameplayStatics::SpawnSound2D(GetWorld(), Sound);
		if (Node->Choices.Num() == 0 && AutoAdvanceDelay > 0.f)
		{
			GetWorld()->GetTimerManager().SetTimer(AutoAdvanceHandle, this, &UDialogueSubsystem::Advance,
				Sound->GetDuration() + AutoAdvanceDelay, false);
		}
	}
	OnNode.Broadcast(*Node, Views);    // UI shows speaker, text (subtitle) and choices
}

void UDialogueSubsystem::Advance()
{
	const FDialogueNode* Node = CurrentDialogue ? CurrentDialogue->FindNode(CurrentNodeId) : nullptr;
	if (!Node || Node->Choices.Num() > 0) { return; }   // choices require Choose()
	EnterNode(Node->NextNode);                           // None -> EndDialogue
}

void UDialogueSubsystem::Choose(int32 ChoiceIndex)
{
	const FDialogueNode* Node = CurrentDialogue ? CurrentDialogue->FindNode(CurrentNodeId) : nullptr;
	if (!Node || !Node->Choices.IsValidIndex(ChoiceIndex)) { return; }
	const FDialogueChoice& Choice = Node->Choices[ChoiceIndex];
	UStoryStateSubsystem* Story = GetStory();
	if (Story && !Story->MeetsCondition(Choice.Condition)) { return; }   // locked
	if (Story) { Story->ApplyFlags(Choice.FlagsToSet); }
	EnterNode(Choice.TargetNode);
}

void UDialogueSubsystem::EndDialogue()
{
	if (!CurrentDialogue) { return; }
	GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceHandle);
	if (Voice) { Voice->Stop(); Voice = nullptr; }
	CurrentDialogue = nullptr;
	CurrentNodeId = NAME_None;
	OnEnded.Broadcast();
}
```

- A world subsystem, because it owns sound and timers and has to reset with the map. Flags live in the game instance.
- `View.Index` is the index in the asset, so a hidden choice doesn't shift what the UI sends back.
- The time of a line is the length of its file, **with the silence at both ends**. Cut the files, or the next line comes late and the subtitle early.
- A sound that loops, or a MetaSound without an end, has no useful `GetDuration()`. Use plain waves for lines.

## 3. Hooking up gameplay and UI

- **Starting**: an interactable NPC component holds `TObjectPtr<UDialogueAsset> Dialogue`. On interact, call
  `GetWorld()->GetSubsystem<UDialogueSubsystem>()->StartDialogue(Dialogue)`. In Blueprint use
  *Get World Subsystem (DialogueSubsystem)*.
- **Widget** (UMG): on construct, bind `OnNode` and `OnEnded`. On `OnNode`, look up the speaker's `UCharacterInfo`
  by tag (display name and color), set the subtitle text, and build choice buttons (disabled when
  `bAvailable` is false) that call `Choose(View.Index)`. With no choices, a "continue" input calls `Advance()`.
  Set the input mode to UI (or Game and UI) while in dialogue, and restore it in `OnEnded`.
- **Camera, bodies, faces**: `unreal-cinematics`.
- **Multiplayer**: run dialogue locally per player, and send flag changes to the server through an RPC on the
  PlayerController that validates them.

## 4. Lines without choices: a Data Table

The row name is the line ID. Fill it from the CSV in git with
`unreal.DataTableFunctionLibrary.fill_data_table_from_csv_file(table, path)` or `DataTableToolset.ImportFile`, and read it with
`Table->FindRow<FRow>(LineId, TEXT("Dialogue"))`. Choices don't fit into a flat table.

## 5. Barks

```cpp
// #include "Engine/DataTable.h", "GameplayTagContainer.h", "StoryStateSubsystem.h"
USTRUCT(BlueprintType)
struct FBarkRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTag Speaker;    // Character.Guard (or a role tag)
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTag Context;    // Bark.Combat.Reload
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Line;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<USoundBase> Voice;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FStoryCondition Condition;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float Weight = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float CooldownSeconds = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Priority = 0;     // higher interrupts lower
};
```

Selection (inside a `UBarkSubsystem : UWorldSubsystem`, with `TMap<FName, double> LastPlayed` per row and
`TMap<TWeakObjectPtr<AActor>, double> SpeakerBusyUntil`):
1. Reject the request if the speaker is busy (unless its priority is higher than the playing bark's) or the global cap is reached (for example 2 barks at once).
2. Candidates are the rows where `RequestTag.MatchesTag(Row.Context)` is true (so a `Bark.Combat.Reload.Shotgun` request
   also accepts generic `Bark.Combat.Reload` rows), whose `Speaker` matches, whose `Condition` passes, and that are off cooldown.
3. Remove the row played most recently by this speaker (no back-to-back repeats).
4. Pick a weighted random row (`FMath::FRandRange(0, TotalWeight)`), play it attached to the speaker
   (`UGameplayStatics::SpawnSoundAttached`), show a world-space or subtitle line, and record the times.
Iterate the table with `Table->GetAllRows<FBarkRow>(TEXT("Barks"), OutRows)` once, and cache the rows by context at startup.

Check: the assets validate, each node has a voice file with its ID, and flags set by choices survive saving and loading.
