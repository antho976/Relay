#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Lever.generated.h"

/** Something to pull a few times. What it looks like is a Blueprint's. */
UCLASS(Blueprintable)
class BENCH_API ALever : public AActor
{
	GENERATED_BODY()

public:
	ALever();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lever", meta = (ClampMin = "1"))
	int32 PullsNeeded = 1;
};
