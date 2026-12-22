#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "EnemyRow.generated.h"

/** One kind of enemy: a row of /Game/Bench/DT_Enemies, which is filled from Data/Enemies.csv. */
USTRUCT(BlueprintType)
struct BENCH_API FEnemyRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	float Health = 100.f;

	/** Walking, in cm a second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	float Speed = 300.f;
};
