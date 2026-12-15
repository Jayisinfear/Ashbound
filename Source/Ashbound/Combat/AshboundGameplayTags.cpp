#include "Combat/AshboundGameplayTags.h"

namespace AshboundTags
{
	UE_DEFINE_GAMEPLAY_TAG(Action_Attacking, TEXT("Ashbound.Action.Attacking"));
	UE_DEFINE_GAMEPLAY_TAG(Action_Guarding, TEXT("Ashbound.Action.Guarding"));
	UE_DEFINE_GAMEPLAY_TAG(Action_Dodging, TEXT("Ashbound.Action.Dodging"));
	UE_DEFINE_GAMEPLAY_TAG(Action_Healing, TEXT("Ashbound.Action.Healing"));
	UE_DEFINE_GAMEPLAY_TAG(Action_Deathblow, TEXT("Ashbound.Action.Deathblow"));
	UE_DEFINE_GAMEPLAY_TAG(Action_Mikiri, TEXT("Ashbound.Action.Mikiri"));
	UE_DEFINE_GAMEPLAY_TAG(Action_JumpKick, TEXT("Ashbound.Action.JumpKick"));
	UE_DEFINE_GAMEPLAY_TAG(Action_Prosthetic, TEXT("Ashbound.Action.Prosthetic"));
	UE_DEFINE_GAMEPLAY_TAG(Action_Grappling, TEXT("Ashbound.Action.Grappling"));

	UE_DEFINE_GAMEPLAY_TAG(Status_LockedOn, TEXT("Ashbound.Status.LockedOn"));
	UE_DEFINE_GAMEPLAY_TAG(Status_Sprinting, TEXT("Ashbound.Status.Sprinting"));
	UE_DEFINE_GAMEPLAY_TAG(Status_HitStun, TEXT("Ashbound.Status.HitStun"));
	UE_DEFINE_GAMEPLAY_TAG(Status_PostureBroken, TEXT("Ashbound.Status.PostureBroken"));
	UE_DEFINE_GAMEPLAY_TAG(Status_Invulnerable, TEXT("Ashbound.Status.Invulnerable"));
	UE_DEFINE_GAMEPLAY_TAG(Status_IFrames, TEXT("Ashbound.Status.IFrames"));
	UE_DEFINE_GAMEPLAY_TAG(Status_PerilousWarning, TEXT("Ashbound.Status.PerilousWarning"));
	UE_DEFINE_GAMEPLAY_TAG(Status_Burning, TEXT("Ashbound.Status.Burning"));
	UE_DEFINE_GAMEPLAY_TAG(Status_Dead, TEXT("Ashbound.Status.Dead"));
	UE_DEFINE_GAMEPLAY_TAG(Status_CanResurrect, TEXT("Ashbound.Status.CanResurrect"));
}
