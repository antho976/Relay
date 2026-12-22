#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Enemy.generated.h"

struct FEnemyRow;

UCLASS()
class BENCH_API AEnemy : public AActor
{
	GENERATED_BODY()

public:
	/** Its row in /Game/Bench/DT_Enemies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	FName Kind = TEXT("Grunt");

	UFUNCTION(BlueprintPure, Category = "Enemy")
	float MaxHealth() const;

	/** What one of its blows takes from the player. */
	UFUNCTION(BlueprintPure, Category = "Enemy")
	float BlowDamage() const;

private:
	const FEnemyRow* Row() const;
};
