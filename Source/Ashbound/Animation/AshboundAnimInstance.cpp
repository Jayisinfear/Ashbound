#include "Animation/AshboundAnimInstance.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Combat/AshboundGameplayTags.h"
#include "AI/AshboundBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "KismetAnimationLibrary.h"

void UAshboundAnimInstance::CacheOwnerReferences()
{
	CachedCharacter = Cast<ACharacter>(TryGetPawnOwner());
	if (!CachedCharacter)
	{
		return;
	}
	CachedMovement = CachedCharacter->GetCharacterMovement();
	CachedCombatState = CachedCharacter->FindComponentByClass<UCombatStateComponent>();
	CachedPosture = CachedCharacter->FindComponentByClass<UPostureComponent>();
	bIsBossOwner = (Cast<AAshboundBossCharacter>(CachedCharacter) != nullptr);
	if (USkeletalMeshComponent* SkelMesh = CachedCharacter->GetMesh(); SkelMesh && !bCapturedBaseMeshZ)
	{
		BaseMeshRelZ = SkelMesh->GetRelativeLocation().Z;
		bCapturedBaseMeshZ = true;
	}
}

void UAshboundAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	CacheOwnerReferences();
}

void UAshboundAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (!CachedCharacter)
	{
		CacheOwnerReferences();
		if (!CachedCharacter)
		{
			return;
		}
	}

	const FVector Velocity = CachedCharacter->GetVelocity();
	const FVector HorizontalVel(Velocity.X, Velocity.Y, 0.0f);
	GroundSpeed = HorizontalVel.Size();
	MovementDirection = UKismetAnimationLibrary::CalculateDirection(HorizontalVel, CachedCharacter->GetActorRotation());
	bShouldMove = (GroundSpeed > 3.0f);
	bIsAirborne = CachedMovement ? CachedMovement->IsFalling() : false;

	if (CachedCombatState)
	{
		ActiveCombatTags = CachedCombatState->GetActiveTags();
		bIsLockedOn = CachedCombatState->HasTag(AshboundTags::Status_LockedOn);
		bIsGuarding = CachedCombatState->HasTag(AshboundTags::Action_Guarding);
		bIsPostureBroken = CachedCombatState->HasTag(AshboundTags::Status_PostureBroken);
		bIsHealing = CachedCombatState->HasTag(AshboundTags::Action_Healing);
		bIsDead = CachedCombatState->HasTag(AshboundTags::Status_Dead);
	}

	// Subtle upper-body idle breathing & guard/strafe posture sway (consumed by AnimGraph ModifyBone node).
	BreathClock += DeltaSeconds;
	const float BreathFreq = bIsLockedOn ? 2.6f : 1.7f;
	const float BreathAmp = bIsLockedOn ? 1.8f : 1.1f;
	UpperBodyBreathPitch = FMath::Sin(BreathClock * BreathFreq) * BreathAmp;
	UpperBodyBreathRot = FRotator(UpperBodyBreathPitch, 0.0f, 0.0f);
	GuardArmBlend = FMath::FInterpTo(GuardArmBlend, (bIsGuarding || bIsLockedOn) ? 1.0f : 0.0f, FMath::Max(DeltaSeconds, 0.001f), 8.0f);
}

void UAshboundAnimInstance::UpdateFootIKGameThread(float DeltaSeconds)
{
	if (!CachedCharacter)
	{
		CacheOwnerReferences();
		if (!CachedCharacter)
		{
			return;
		}
	}
	// Live dual-foot ground-trace Foot IK solver executed safely on the game thread!
	USkeletalMeshComponent* SkelMesh = CachedCharacter->GetMesh();
	UWorld* World = CachedCharacter->GetWorld();
	const bool bAirNow = CachedMovement ? CachedMovement->IsFalling() : false;
	const bool bDeadNow = CachedCombatState && CachedCombatState->HasTag(AshboundTags::Status_Dead);
	const bool bRolling = CachedCombatState && CachedCombatState->HasTag(AshboundTags::Action_Dodging);
	const bool bAttacking = CachedCombatState && CachedCombatState->HasTag(AshboundTags::Action_Attacking);
	const float Speed2DNow = CachedCharacter->GetVelocity().Size2D();
	bEnableFootIK = SkelMesh && World && !bAirNow && !bDeadNow && !bRolling && !bAttacking && !bIsBossOwner && Speed2DNow < 30.0f;
	const float InterpSpd = FMath::Max(DeltaSeconds, 0.001f);
	if (bEnableFootIK && SkelMesh->DoesSocketExist(TEXT("foot_l")) && SkelMesh->DoesSocketExist(TEXT("foot_r")))
	{
		const float ActorBottomZ = CachedCharacter->GetActorLocation().Z + BaseMeshRelZ;
		FCollisionQueryParams IKParams(SCENE_QUERY_STAT(AshboundFootIK), false, CachedCharacter);
		auto TraceFoot = [&](FName BoneName, float& OutZ, FRotator& OutRot) -> bool
		{
			const FVector FootWorld = SkelMesh->GetSocketLocation(BoneName);
			const FVector Start(FootWorld.X, FootWorld.Y, FootWorld.Z + 48.0f);
			const FVector End(FootWorld.X, FootWorld.Y, ActorBottomZ - 36.0f);
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, IKParams))
			{
				OutZ = FMath::Clamp(Hit.ImpactPoint.Z - ActorBottomZ, -18.0f, 14.0f);
				const FVector N = Hit.ImpactNormal;
				OutRot = FRotator(
					FMath::Clamp(-FMath::RadiansToDegrees(FMath::Atan2(N.X, FMath::Max(0.1f, N.Z))), -25.0f, 25.0f),
					0.0f,
					FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(N.Y, FMath::Max(0.1f, N.Z))), -25.0f, 25.0f));
				return true;
			}
			return false;
		};
		float TargetL = 0.0f, TargetR = 0.0f;
		FRotator RotL = FRotator::ZeroRotator, RotR = FRotator::ZeroRotator;
		const bool bHitL = TraceFoot(TEXT("foot_l"), TargetL, RotL);
		const bool bHitR = TraceFoot(TEXT("foot_r"), TargetR, RotR);
		const float TargetPelvis = (bHitL && bHitR) ? FMath::Clamp(FMath::Min(TargetL, TargetR), -12.0f, 6.0f) : 0.0f;
		LeftFootEffectorZ = FMath::FInterpTo(LeftFootEffectorZ, bHitL ? (TargetL - TargetPelvis) : 0.0f, InterpSpd, 14.0f);
		RightFootEffectorZ = FMath::FInterpTo(RightFootEffectorZ, bHitR ? (TargetR - TargetPelvis) : 0.0f, InterpSpd, 14.0f);
		// Convert pure-vertical component-space offset into each foot bone's local space (zero XY snap!)
		const FQuat FootLQuat = SkelMesh->GetSocketTransform(TEXT("foot_l"), RTS_Component).GetRotation();
		const FQuat FootRQuat = SkelMesh->GetSocketTransform(TEXT("foot_r"), RTS_Component).GetRotation();
		LeftFootEffectorLoc = FootLQuat.UnrotateVector(FVector(0.0f, 0.0f, LeftFootEffectorZ));
		RightFootEffectorLoc = FootRQuat.UnrotateVector(FVector(0.0f, 0.0f, RightFootEffectorZ));
		PelvisOffsetZ = FMath::FInterpTo(PelvisOffsetZ, TargetPelvis, InterpSpd, 12.0f);
		LeftFootRot = FMath::RInterpTo(LeftFootRot, RotL, InterpSpd, 12.0f);
		RightFootRot = FMath::RInterpTo(RightFootRot, RotR, InterpSpd, 12.0f);
		if (bCapturedBaseMeshZ)
		{
			FVector Rel = SkelMesh->GetRelativeLocation();
			Rel.Z = BaseMeshRelZ + PelvisOffsetZ;
			SkelMesh->SetRelativeLocation(Rel);
		}
	}
	else
	{
		LeftFootEffectorZ = FMath::FInterpTo(LeftFootEffectorZ, 0.0f, InterpSpd, 10.0f);
		RightFootEffectorZ = FMath::FInterpTo(RightFootEffectorZ, 0.0f, InterpSpd, 10.0f);
		LeftFootEffectorLoc = FMath::VInterpTo(LeftFootEffectorLoc, FVector(0.0f, 0.0f, LeftFootEffectorZ), InterpSpd, 14.0f);
		RightFootEffectorLoc = FMath::VInterpTo(RightFootEffectorLoc, FVector(0.0f, 0.0f, RightFootEffectorZ), InterpSpd, 14.0f);
		PelvisOffsetZ = FMath::FInterpTo(PelvisOffsetZ, 0.0f, InterpSpd, 10.0f);
		LeftFootRot = FMath::RInterpTo(LeftFootRot, FRotator::ZeroRotator, InterpSpd, 10.0f);
		RightFootRot = FMath::RInterpTo(RightFootRot, FRotator::ZeroRotator, InterpSpd, 10.0f);
		if (bCapturedBaseMeshZ && !bIsBossOwner && !bDeadNow && SkelMesh)
		{
			FVector Rel = SkelMesh->GetRelativeLocation();
			Rel.Z = BaseMeshRelZ + PelvisOffsetZ;
			SkelMesh->SetRelativeLocation(Rel);
		}
	}
}
