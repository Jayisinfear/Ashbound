#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

namespace AshboundTags
{
	// Orthogonal Action Tags (what the character is currently doing)
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Action_Attacking);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Action_Guarding);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Action_Dodging);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Action_Healing);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Action_Deathblow);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Action_Mikiri);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Action_JumpKick);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Action_Prosthetic);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Action_Grappling);

	// Orthogonal Status Tags (conditions currently affecting the character)
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Status_LockedOn);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Status_Sprinting);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Status_HitStun);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Status_PostureBroken);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Status_Invulnerable);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Status_IFrames);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Status_PerilousWarning);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Status_Burning);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Status_Dead);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Status_CanResurrect);
}
