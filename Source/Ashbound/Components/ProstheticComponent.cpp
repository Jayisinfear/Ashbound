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
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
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

	AActor* SafeTarget = (TargetActor && IsValid(TargetActor) && TargetActor != Owner) ? TargetActor : nullptr;
	const FVector OwnerLoc = Owner->GetActorLocation();
	const FVector TargetAim = SafeTarget
		? (SafeTarget->GetActorLocation() + FVector(0.0f, 0.0f, 20.0f))
		: (OwnerLoc + Owner->GetActorForwardVector() * ShurikenRange + FVector(0.0f, 0.0f, 30.0f));
	FVector LaunchDir2D = TargetAim - OwnerLoc;
	LaunchDir2D.Z = 0.0f;
	if (!LaunchDir2D.Normalize())
	{
		LaunchDir2D = Owner->GetActorForwardVector().GetSafeNormal2D();
		if (LaunchDir2D.IsNearlyZero())
		{
			return false;
		}
	}
	float SpawnForwardOffset = FMath::Max(90.0f, Owner->GetSimpleCollisionRadius() + 48.0f);
	if (const ACharacter* OwnerChar = Cast<ACharacter>(Owner))
	{
		if (const UCapsuleComponent* Capsule = OwnerChar->GetCapsuleComponent())
		{
			// Projectile sphere radius (14cm) + clearance (34cm) keeps spawn completely outside capsule.
			SpawnForwardOffset = FMath::Max(SpawnForwardOffset, Capsule->GetScaledCapsuleRadius() + 48.0f);
		}
	}
	const FVector Start = OwnerLoc + LaunchDir2D * SpawnForwardOffset + FVector(0.0f, 0.0f, 30.0f);
	const FVector ToTarget = TargetAim - Start;
	if (ToTarget.IsNearlyZero())
	{
		return false;
	}
	const FRotator LaunchRot = ToTarget.Rotation();
	const FTransform SpawnTransform(LaunchRot, Start);

	if (UCombatStateComponent* OwnerCombat = Owner->FindComponentByClass<UCombatStateComponent>())
	{
		OwnerCombat->TryPlayProstheticCastAnimation();
	}

	if (AAshboundShurikenProjectile* Proj = GetWorld()->SpawnActorDeferred<AAshboundShurikenProjectile>(
		AAshboundShurikenProjectile::StaticClass(),
		SpawnTransform,
		Owner,
		Cast<APawn>(Owner),
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Proj->InitProjectile(Owner, SafeTarget, 12.0f, 18.0f);
		Proj->FinishSpawning(SpawnTransform);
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
