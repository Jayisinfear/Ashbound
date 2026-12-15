#include "Components/ProstheticComponent.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/PostureComponent.h"
#include "Combat/AshboundGameplayTags.h"
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

UProstheticComponent::UProstheticComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	RemainingEmblems = MaxSpiritEmblems;
}

void UProstheticComponent::CycleProsthetic()
{
	switch (ActiveProsthetic)
	{
	case EProstheticType::LoadedShuriken:
		ActiveProsthetic = EProstheticType::ShinobiFirecracker;
		break;
	case EProstheticType::ShinobiFirecracker:
		ActiveProsthetic = EProstheticType::FlameVent;
		break;
	default:
		ActiveProsthetic = EProstheticType::LoadedShuriken;
		break;
	}
}

bool UProstheticComponent::TryUseActiveProsthetic(AActor* TargetActor)
{
	const int32 Cost = (ActiveProsthetic == EProstheticType::LoadedShuriken) ? 1 : (ActiveProsthetic == EProstheticType::ShinobiFirecracker ? 2 : 3);
	if (RemainingEmblems < Cost)
	{
		return false;
	}

	bool bSuccess = false;
	switch (ActiveProsthetic)
	{
	case EProstheticType::LoadedShuriken:
		bSuccess = ExecuteShuriken(TargetActor);
		break;
	case EProstheticType::ShinobiFirecracker:
		bSuccess = ExecuteFirecracker();
		break;
	case EProstheticType::FlameVent:
		bSuccess = ExecuteFlameVent();
		break;
	}

	if (bSuccess)
	{
		RemainingEmblems -= Cost;
	}
	return bSuccess;
}

bool UProstheticComponent::ExecuteShuriken(AActor* TargetActor)
{
	AActor* Owner = GetOwner();
	if (!Owner || !GetWorld())
	{
		return false;
	}
	if (TargetActor && !IsValid(TargetActor))
	{
		return false;
	}

	const FVector Start = Owner->GetActorLocation() + FVector(0.0f, 0.0f, 45.0f);
	const FVector TargetAim = TargetActor ? (TargetActor->GetActorLocation() + FVector(0.0f, 0.0f, 45.0f)) : (Start + Owner->GetActorForwardVector() * ShurikenRange);
	const FVector ToTarget = TargetAim - Start;
	if (ToTarget.IsNearlyZero() || (TargetActor && ToTarget.SizeSquared() > FMath::Square(ShurikenRange)))
	{
		return false;
	}
	const FVector Dir = ToTarget.GetSafeNormal();
	const FVector End = Start + Dir * ShurikenRange;

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AshboundShuriken), false, Owner);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Pawn, Params) || !IsValid(Hit.GetActor()))
	{
		return false;
	}
	if (TargetActor && Hit.GetActor() != TargetActor)
	{
		return false;
	}

	if (UPostureComponent* TargetPosture = Hit.GetActor()->FindComponentByClass<UPostureComponent>())
	{
		TargetPosture->ApplyHealthDamage(12.0f);
		TargetPosture->ApplyPostureDamage(18.0f, true);
		if (const UCombatStateComponent* OwnerCombat = Owner->FindComponentByClass<UCombatStateComponent>())
		{
			if (const UCombatFeedbackDataAsset* Feedback = OwnerCombat->FeedbackData)
			{
				if (Feedback->BlockSparkVFX)
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Feedback->BlockSparkVFX, Hit.ImpactPoint);
				}
				if (Feedback->DeflectClangSFX)
				{
					UGameplayStatics::PlaySoundAtLocation(GetWorld(), Feedback->DeflectClangSFX, Hit.ImpactPoint);
				}
			}
		}
		return true;
	}
	return false;
}

bool UProstheticComponent::ExecuteFirecracker()
{
	AActor* Owner = GetOwner();
	if (!Owner || !GetWorld())
	{
		return false;
	}

	bool bAffectedAny = false;
	TSet<AActor*> SeenActors;
	TArray<FOverlapResult> Overlaps;
	const FVector Origin = Owner->GetActorLocation() + Owner->GetActorForwardVector() * 140.0f;
	if (GetWorld()->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(FirecrackerRadius)))
	{
		for (const FOverlapResult& Res : Overlaps)
		{
			AActor* HitActor = Res.GetActor();
			if (!IsValid(HitActor) || HitActor == Owner || SeenActors.Contains(HitActor))
			{
				continue;
			}
			SeenActors.Add(HitActor);
			if (UPostureComponent* TargetPosture = HitActor->FindComponentByClass<UPostureComponent>())
			{
				TargetPosture->ApplyPostureDamage(32.0f, true);
				bAffectedAny = true;
			}
			if (UCombatStateComponent* TargetState = HitActor->FindComponentByClass<UCombatStateComponent>())
			{
				TargetState->ApplyBriefHitStun(1.25f);
				bAffectedAny = true;
			}
		}
	}
	if (bAffectedAny)
	{
		if (const UCombatStateComponent* OwnerCombat = Owner->FindComponentByClass<UCombatStateComponent>())
		{
			if (const UCombatFeedbackDataAsset* Feedback = OwnerCombat->FeedbackData)
			{
				if (Feedback->DeflectSparkVFX)
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Feedback->DeflectSparkVFX, Origin);
				}
				if (Feedback->MikiriStompSFX)
				{
					UGameplayStatics::PlaySoundAtLocation(GetWorld(), Feedback->MikiriStompSFX, Origin);
				}
			}
		}
	}
	return bAffectedAny;
}

bool UProstheticComponent::ExecuteFlameVent()
{
	AActor* Owner = GetOwner();
	if (!Owner || !GetWorld())
	{
		return false;
	}

	bool bAffectedAny = false;
	TSet<AActor*> SeenActors;
	TArray<FOverlapResult> Overlaps;
	const FVector Origin = Owner->GetActorLocation() + Owner->GetActorForwardVector() * 120.0f;
	if (GetWorld()->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(FlameVentRadius)))
	{
		for (const FOverlapResult& Res : Overlaps)
		{
			AActor* HitActor = Res.GetActor();
			if (!IsValid(HitActor) || HitActor == Owner || SeenActors.Contains(HitActor))
			{
				continue;
			}
			SeenActors.Add(HitActor);
			if (UPostureComponent* TargetPosture = HitActor->FindComponentByClass<UPostureComponent>())
			{
				TargetPosture->ApplyHealthDamage(28.0f);
				TargetPosture->SetBurningState(true);
				bAffectedAny = true;
			}
		}
	}
	if (bAffectedAny)
	{
		if (const UCombatStateComponent* OwnerCombat = Owner->FindComponentByClass<UCombatStateComponent>())
		{
			if (const UCombatFeedbackDataAsset* Feedback = OwnerCombat->FeedbackData)
			{
				if (Feedback->FleshHitVFX)
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Feedback->FleshHitVFX, Origin);
				}
				if (Feedback->PerilousAlertSFX)
				{
					UGameplayStatics::PlaySoundAtLocation(GetWorld(), Feedback->PerilousAlertSFX, Origin);
				}
			}
		}
	}
	return bAffectedAny;
}
