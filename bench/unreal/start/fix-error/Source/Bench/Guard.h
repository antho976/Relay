#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Guard.generated.h"

/** Walks back to its post. */
UCLASS()
class BENCH_API AGuard : public ACharacter
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guard", meta = (MakeEditWidget))
	FVector Post = FVector::ZeroVector;

	UFUNCTION(BlueprintCallable, Category = "Guard")
	bool ReturnToPost();
};
