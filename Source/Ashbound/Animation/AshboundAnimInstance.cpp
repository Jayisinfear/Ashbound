#include "Animation/AshboundAnimInstance.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Combat/AshboundGameplayTags.h"
#include "KismetAnimationLibrary.h"

void UAshboundAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	CachedCharacter = Cast<ACharacter>(TryGetPawnOwner());
	if (CachedCharacter)
	{
		CachedMovement = CachedCharacter->GetCharacterMovement();
		CachedCombatState = CachedCharacter->FindComponentByClass<UCombatStateComponent>();
		CachedPosture = CachedCharacter->FindComponentByClass<UPostureComponent>();
	}
}

void UAshboundAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (!CachedCharacter)
	{
		CachedCharacter = Cast<ACharacter>(TryGetPawnOwner());
		if (!CachedCharacter)
		{
			return;
		}
		CachedMovement = CachedCharacter->GetCharacterMovement();
		CachedCombatState = CachedCharacter->FindComponentByClass<UCombatStateComponent>();
		CachedPosture = CachedCharacter->FindComponentByClass<UPostureComponent>();
	}

	const FVector Velocity = CachedCharacter->GetVelocity();
	const FVector HorizontalVel(Velocity.X, Velocity.Y, 0.0f);
	GroundSpeed = HorizontalVel.Size();
	MovementDirection = UKismetAnimationLibrary::CalculateDirection(HorizontalVel, CachedCharacter->GetActorRotation());

	if (CachedMovement)
	{
		bIsAirborne = CachedMovement->IsFalling();
		bShouldMove = (GroundSpeed > 3.0f) && !CachedMovement->GetCurrentAcceleration().IsNearlyZero();
	}

	if (CachedCombatState)
	{
		ActiveCombatTags = CachedCombatState->GetActiveTags();
		bIsLockedOn = CachedCombatState->HasTag(AshboundTags::Status_LockedOn);
		bIsGuarding = CachedCombatState->HasTag(AshboundTags::Action_Guarding);
		bIsPostureBroken = CachedCombatState->HasTag(AshboundTags::Status_PostureBroken);
		bIsHealing = CachedCombatState->HasTag(AshboundTags::Action_Healing);
		bIsDead = CachedCombatState->HasTag(AshboundTags::Status_Dead);
	}
}
