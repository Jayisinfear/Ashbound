#include "Components/GrappleComponent.h"
#include "World/GrapplePoint.h"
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

	TArray<AActor*> Points;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AGrapplePoint::StaticClass(), Points);

	AGrapplePoint* Best = nullptr;
	float BestScore = -1.0f;
	const FVector Origin = Owner->GetActorLocation();
	const FVector Fwd = Owner->GetActorForwardVector();

	for (AActor* Actor : Points)
	{
		AGrapplePoint* Pt = Cast<AGrapplePoint>(Actor);
		if (!Pt)
		{
			continue;
		}
		const FVector ToPt = Pt->GetActorLocation() - Origin;
		const float Dist = ToPt.Size();
		if (Dist > MaxGrappleRange || Dist < 120.0f)
		{
			continue;
		}
		const float Dot = FVector::DotProduct(Fwd, ToPt / Dist);
		const float Score = Dot - (Dist / FMath::Max(1.0f, MaxGrappleRange)) * 0.25f;
		if (Dot > 0.35f && Score > BestScore)
		{
			BestScore = Score;
			Best = Pt;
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
		if (UCharacterMovementComponent* Move = Char->GetCharacterMovement())
		{
			const EMovementMode RestoreMode = (PreviousMovementMode != MOVE_None && PreviousMovementMode != MOVE_Flying)
				? PreviousMovementMode
				: MOVE_Walking;
			Move->SetMovementMode(RestoreMode);
		}
		if (UCombatStateComponent* State = Char->FindComponentByClass<UCombatStateComponent>())
		{
			State->RemoveStatusTag(AshboundTags::Action_Grappling);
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

	bIsGrappling = true;
	ActiveTarget = Target;
	GrappleElapsed = 0.0f;
	GrappleStartLoc = Char->GetActorLocation();
	GrappleEndLoc = Target->GetLandingLocation();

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

	GrappleEndLoc = ActiveTarget->GetLandingLocation();
	GrappleElapsed += DeltaTime;
	const float Alpha = FMath::Clamp(GrappleElapsed / FMath::Max(0.1f, GrappleDurationSec), 0.0f, 1.0f);
	const float ArcLift = FMath::Sin(Alpha * PI) * 180.0f;
	const FVector Pos = FMath::Lerp(GrappleStartLoc, GrappleEndLoc, Alpha) + FVector(0.0f, 0.0f, ArcLift);

	FHitResult SweepHit;
	Char->SetActorLocation(Pos, true, &SweepHit);
	if (SweepHit.IsValidBlockingHit())
	{
		EndGrapple(Char);
		return;
	}

	if (Alpha >= 1.0f)
	{
		EndGrapple(Char);
	}
}
