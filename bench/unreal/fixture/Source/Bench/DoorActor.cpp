#include "DoorActor.h"

#include "Components/SceneComponent.h"

ADoorActor::ADoorActor()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADoorActor::Open()
{
	bOpening = true;
}

void ADoorActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bOpening)
	{
		Openness = FMath::Min(1.f, Openness + DeltaSeconds / 1.2f);
	}
}
