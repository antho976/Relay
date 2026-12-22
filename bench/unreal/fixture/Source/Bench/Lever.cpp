#include "Lever.h"

#include "Components/SceneComponent.h"

ALever::ALever()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}
