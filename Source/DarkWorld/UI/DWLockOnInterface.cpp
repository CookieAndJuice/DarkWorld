// Fill out your copyright notice in the Description page of Project Settings.


#include "DWLockOnInterface.h"


// Add default functionality here for any IDWLockOnInterface functions that are not pure virtual.
USceneComponent* IDWLockOnInterface::ResolveLockOnAnchorComponent(AActor* Target)
{
	if (!IsValid(Target))
	{
		return nullptr;
	}
	
	const IDWLockOnInterface* LockOnTarget = Cast<IDWLockOnInterface>(Target);
	
	USceneComponent* Anchor = LockOnTarget ? LockOnTarget->GetLockOnAnchorComponent() : nullptr;
	return Anchor;
}
