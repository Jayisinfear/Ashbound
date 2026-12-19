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

	// Live dual-foot ground-trace Foot IK solver + smooth grounded pelvis planting (skip during boss death sequence!).
	USkeletalMeshComponent* SkelMesh = CachedCharacter->GetMesh();
	UWorld* World = CachedCharacter->GetWorld();
	const bool bRolling = CachedCombatState && CachedCombatState->HasTag(AshboundTags::Action_Dodging);
	bEnableFootIK = SkelMesh && World && !bIsAirborne && !bIsDead && !bRolling && !bIsBossOwner;
	if (bEnableFootIK && SkelMesh->DoesSocketExist(TEXT("foot_l")) && SkelMesh->DoesSocketExist(TEXT("foot_r")))
	{
		const float ActorBottomZ = CachedCharacter->GetActorLocation().Z + BaseMeshRelZ;
		FCollisionQueryParams IKParams(SCENE_QUERY_STAT(AshboundFootIK), false, CachedCharacter);
		auto TraceFoot = [&](FName BoneName, float& OutZ, FRotator& OutRot) -> bool
		{
			const FVector FootWorld = SkelMesh->GetSocketLocation(BoneName);
			const FVector Start(FootWorld.X, FootWorld.Y, ActorBottomZ + 48.0f);
			const FVector End(FootWorld.X, FootWorld.Y, ActorBottomZ - 36.0f);
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, IKParams))
			{
				OutZ = FMath::Clamp(Hit.ImpactPoint.Z - ActorBottomZ, -22.0f, 16.0f);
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
		const float TargetPelvis = (bHitL && bHitR) ? FMath::Clamp(FMath::Min(TargetL, TargetR), -14.0f, 8.0f) : 0.0f;
		const float InterpSpd = FMath::Max(DeltaSeconds, 0.001f);
		LeftFootEffectorZ = FMath::FInterpTo(LeftFootEffectorZ, bHitL ? (TargetL - TargetPelvis) : 0.0f, InterpSpd, 14.0f);
		RightFootEffectorZ = FMath::FInterpTo(RightFootEffectorZ, bHitR ? (TargetR - TargetPelvis) : 0.0f, InterpSpd, 14.0f);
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
	else if (bCapturedBaseMeshZ && !bIsBossOwner && !bIsDead && SkelMesh)
	{
		LeftFootEffectorZ = FMath::FInterpTo(LeftFootEffectorZ, 0.0f, DeltaSeconds, 10.0f);
		RightFootEffectorZ = FMath::FInterpTo(RightFootEffectorZ, 0.0f, DeltaSeconds, 10.0f);
		PelvisOffsetZ = FMath::FInterpTo(PelvisOffsetZ, 0.0f, DeltaSeconds, 10.0f);
		FVector Rel = SkelMesh->GetRelativeLocation();
		Rel.Z = BaseMeshRelZ + PelvisOffsetZ;
		SkelMesh->SetRelativeLocation(Rel);
	}
}
