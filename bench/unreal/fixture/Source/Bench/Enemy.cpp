#include "Enemy.h"

#include "EnemyRow.h"

const FEnemyRow* AEnemy::Row() const
{
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Bench/DT_Enemies.DT_Enemies"));
	return Table ? Table->FindRow<FEnemyRow>(Kind, TEXT("AEnemy::Row")) : nullptr;
}

float AEnemy::MaxHealth() const
{
	const FEnemyRow* Mine = Row();
	return Mine ? Mine->Health : 1.f;
}

float AEnemy::BlowDamage() const
{
	return 18.f;
}
