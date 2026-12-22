#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DoorActor.generated.h"

/** A door that slides open once and stays open. */
UCLASS()
class BENCH_API ADoorActor : public AActor
{
	GENERATED_BODY()

public:
	ADoorActor();
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Door")
	void Open();

	/** 0 is shut, 1 is open. */
	UFUNCTION(BlueprintPure, Category = "Door")
	float GetOpenness() const { return Openness; }

private:
	float Openness = 0.f;
	bool bOpening = false;
};
