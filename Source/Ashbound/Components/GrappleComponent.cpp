#include "Components/GrappleComponent.h"
#include "World/GrapplePoint.h"
#include "World/AshboundWorldSubsystem.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/AshboundGameplayTags.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

UGrappleComponent::UGrappleComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

AGrapplePoint* UGrappleComponent::FindBestGrapplePoint() const
{
	AActor* Owner = GetOwner();
	if (!Owner || !GetWorld())
	{
		return nullptr;
	}

	TArray<AGrapplePoint*> Points;
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		Reg->GetRegisteredGrapplePoints(Points);
	}
	if (Points.Num() == 0)
	{
		return nullptr;
	}

	AGrapplePoint* Best = nullptr;
	float BestScore = -1.0f;
	const FVector Origin = Owner->GetActorLocation();
	FVector ViewFwd = Owner->GetActorForwardVector();
	if (const APawn* OwnerPawn = Cast<APawn>(Owner))
	{
		if (const AController* Ctrl = OwnerPawn->GetController())
		{
			ViewFwd = Ctrl->GetControlRotation().Vector();
		}
	}

	for (AGrapplePoint* Pt : Points)
	{
		if (!Pt)
		{
			continue;
		}
		const FVector ToPt = Pt->GetActorLocation() - Origin;
		const float Dist = ToPt.Size();
		if (Dist > MaxGrappleRange || Dist < 180.0f)
		{
			continue;
		}
		const float Dot = FVector::DotProduct(ViewFwd, ToPt / Dist);
		const float Score = Dot - (Dist / FMath::Max(1.0f, MaxGrappleRange)) * 0.25f;
		if (Dot > 0.62f && Score > BestScore)
		{
			FHitResult VisHit;
			FCollisionQueryParams VisParams(SCENE_QUERY_STAT(AshboundGrappleLoS), false, Owner);
			VisParams.AddIgnoredActor(Pt);
			if (!GetWorld()->LineTraceSingleByChannel(VisHit, Origin + FVector(0.0f, 0.0f, 50.0f), Pt->GetActorLocation(), ECC_Visibility, VisParams))
			{
				BestScore = Score;
				Best = Pt;
			}
		}
	}
	return Best;
}

void UGrappleComponent::EndGrapple(ACharacter* Char)
{
	bIsGrappling = false;
	ActiveTarget.Reset();
	if (Char)
	{
		bool bIsDead = false;
		if (UCombatStateComponent* State = Char->FindComponentByClass<UCombatStateComponent>())
		{
			bIsDead = State->HasTag(AshboundTags::Status_Dead);
			State->RemoveStatusTag(AshboundTags::Action_Grappling);
		}
		if (!bIsDead)
		{
			if (UCharacterMovementComponent* Move = Char->GetCharacterMovement())
			{
				const EMovementMode RestoreMode = (PreviousMovementMode != MOVE_None && PreviousMovementMode != MOVE_Flying)
					? PreviousMovementMode
					: MOVE_Walking;
				Move->SetMovementMode(RestoreMode);
			}
		}
	}
}

bool UGrappleComponent::TryStartGrapple()
{
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	AGrapplePoint* Target = FindBestGrapplePoint();
	UCharacterMovementComponent* Move = Char ? Char->GetCharacterMovement() : nullptr;
	if (!Char || !Target || !Move || bIsGrappling)
	{
		return false;
	}
	if (const UCombatStateComponent* State = Char->FindComponentByClass<UCombatStateComponent>())
	{
		if (State->HasTag(AshboundTags::Status_Dead) || State->HasTag(AshboundTags::Status_PostureBroken))
		{
			return false;
		}
	}

	bIsGrappling = true;
	ActiveTarget = Target;
	GrappleElapsed = 0.0f;
	GrappleStartLoc = Char->GetActorLocation();
	const FVector RawEnd = Target->GetLandingLocation();
	const FVector ApproachDir = (RawEnd - GrappleStartLoc).GetSafeNormal2D();
	GrappleEndLoc = RawEnd - ApproachDir * 28.0f + FVector(0.0f, 0.0f, 12.0f);
	if (!ApproachDir.IsNearlyZero())
	{
		Char->SetActorRotation(ApproachDir.Rotation());
	}

	PreviousMovementMode = Move->MovementMode;
	Move->SetMovementMode(MOVE_Flying);
	Move->StopMovementImmediately();
	if (UCombatStateComponent* State = Char->FindComponentByClass<UCombatStateComponent>())
	{
		State->AddStatusTag(AshboundTags::Action_Grappling);
	}
	return true;
}

void UGrappleComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bIsGrappling)
	{
		return;
	}

	ACharacter* Char = Cast<ACharacter>(GetOwner());
	if (!Char || !ActiveTarget.IsValid())
	{
		EndGrapple(Char);
		return;
	}
	if (const UCombatStateComponent* State = Char->FindComponentByClass<UCombatStateComponent>())
	{
		if (State->HasTag(AshboundTags::Status_Dead) || State->HasTag(AshboundTags::Status_PostureBroken))
		{
			EndGrapple(Char);
			return;
		}
	}
	if (!FMath::IsFinite(DeltaTime) || DeltaTime <= 0.0f)
	{
		return;
	}

	GrappleElapsed += DeltaTime;
	const float Alpha = FMath::Clamp(GrappleElapsed / FMath::Max(0.1f, GrappleDurationSec), 0.0f, 1.0f);
	const float TotalDist = FVector::Dist(GrappleStartLoc, GrappleEndLoc);
	const float ArcLift = FMath::Sin(Alpha * PI) * FMath::Min(110.0f, TotalDist * 0.10f);
	const FVector Pos = FMath::Lerp(GrappleStartLoc, GrappleEndLoc, Alpha) + FVector(0.0f, 0.0f, ArcLift);

	FHitResult SweepHit;
	Char->SetActorLocation(Pos, true, &SweepHit);
	if (SweepHit.IsValidBlockingHit())
	{
		PreviousMovementMode = MOVE_Falling;
		EndGrapple(Char);
		return;
	}

	if (Alpha >= 1.0f)
	{
		EndGrapple(Char);
	}
}
