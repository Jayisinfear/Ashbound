#include "Components/ProstheticComponent.h"
#include "Components/AshboundShurikenProjectile.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/PostureComponent.h"
#include "Combat/AshboundGameplayTags.h"
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Components/PointLightComponent.h"
#include "TimerManager.h"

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

	const FVector Start = Owner->GetActorLocation() + Owner->GetActorForwardVector() * 55.0f + FVector(0.0f, 0.0f, 30.0f);
	const FVector TargetAim = TargetActor ? (TargetActor->GetActorLocation() + FVector(0.0f, 0.0f, 20.0f)) : (Start + Owner->GetActorForwardVector() * ShurikenRange);
	const FVector ToTarget = TargetAim - Start;
	if (ToTarget.IsNearlyZero())
	{
		return false;
	}
	const FRotator LaunchRot = ToTarget.Rotation();

	if (UCombatStateComponent* OwnerCombat = Owner->FindComponentByClass<UCombatStateComponent>())
	{
		OwnerCombat->TryPlayProstheticCastAnimation();
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Owner;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AAshboundShurikenProjectile* Proj = GetWorld()->SpawnActor<AAshboundShurikenProjectile>(Start, LaunchRot, SpawnParams))
	{
		Proj->InitProjectile(Owner, TargetActor, 12.0f, 18.0f);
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
			}
			if (UCombatStateComponent* TargetState = HitActor->FindComponentByClass<UCombatStateComponent>())
			{
				TargetState->ApplyBriefHitStun(1.25f);
			}
		}
	}

	if (UCombatStateComponent* OwnerCombat = Owner->FindComponentByClass<UCombatStateComponent>())
	{
		OwnerCombat->TryPlayProstheticCastAnimation();
		if (const UCombatFeedbackDataAsset* Feedback = OwnerCombat->FeedbackData)
		{
			UNiagaraSystem* Fx = Feedback->FirecrackerVFX ? Feedback->FirecrackerVFX.Get() : Feedback->DeflectSparkVFX.Get();
			if (Fx)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Fx, Origin);
			}
			if (Feedback->MikiriStompSFX)
			{
				UGameplayStatics::PlaySoundAtLocation(GetWorld(), Feedback->MikiriStompSFX, Origin);
			}
		}
	}
	return true;
}

bool UProstheticComponent::ExecuteFlameVent()
{
	AActor* Owner = GetOwner();
	if (!Owner || !GetWorld())
	{
		return false;
	}

	TSet<AActor*> SeenActors;
	TArray<FOverlapResult> Overlaps;
	const FVector Fwd = Owner->GetActorForwardVector().GetSafeNormal2D();
	const FVector Origin = Owner->GetActorLocation() + Fwd * 130.0f;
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
			}
		}
	}

	if (UCombatStateComponent* OwnerCombat = Owner->FindComponentByClass<UCombatStateComponent>())
	{
		OwnerCombat->TryPlayProstheticCastAnimation();
		if (const UCombatFeedbackDataAsset* Feedback = OwnerCombat->FeedbackData)
		{
			UNiagaraSystem* FireFx = Feedback->FlameVentVFX ? Feedback->FlameVentVFX.Get() : Feedback->FleshHitVFX.Get();
			if (FireFx)
			{
				for (int32 i = 0; i < 3; ++i)
				{
					const FVector FlamePt = Owner->GetActorLocation() + Fwd * (75.0f + i * 65.0f) + FVector(0.0f, 0.0f, 15.0f);
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), FireFx, FlamePt, Fwd.Rotation());
				}
			}
			if (Feedback->PerilousAlertSFX)
			{
				UGameplayStatics::PlaySoundAtLocation(GetWorld(), Feedback->PerilousAlertSFX, Origin);
			}
		}
	}
	return true;
}
