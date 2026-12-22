#include "Guard.h"

bool AGuard::ReturnToPost()
{
	AAIController* Brain = Cast<AAIController>(GetController());
	if (!Brain)
	{
		return false;
	}
	return Brain->MoveToLocation(GetActorTransform().TransformPosition(Post), 50.f) != EPathFollowingRequestResult::Failed;
}
