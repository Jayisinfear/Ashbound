#include "Combat/WeaponTraceComponent.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/CombatDebugSubsystem.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Ashbound.h"

UWeaponTraceComponent::UWeaponTraceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UWeaponTraceComponent::BeginPlay()
{
	Super::BeginPlay();

	if (ACharacter* OwnerChar = Cast<ACharacter>(GetOwner()))
	{
		CachedMesh = OwnerChar->GetMesh();
		if (USkeletalMeshComponent* MeshComp = CachedMesh.Get())
		{
			AddTickPrerequisiteComponent(MeshComp);
		}
	}

	ValidateWeaponSockets();
}

void UWeaponTraceComponent::ValidateWeaponSockets() const
{
	USkeletalMeshComponent* MeshComp = CachedMesh.Get();
	if (!MeshComp)
	{
		return;
	}

	const bool bHasBase = MeshComp->DoesSocketExist(BaseSocketName);
	const bool bHasTip = MeshComp->DoesSocketExist(TipSocketName);
	if (!bHasBase || !bHasTip)
	{
		const FString Msg = FString::Printf(
			TEXT("[Ashbound] %s missing sockets (%s / %s); using fallback hand/forward trace until sockets are added."),
			*GetNameSafe(GetOwner()),
			*BaseSocketName.ToString(),
			*TipSocketName.ToString());
		UE_LOG(LogAshbound, Warning, TEXT("%s"), *Msg);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 6.0f, FColor::Yellow, Msg);
		}
	}
}

void UWeaponTraceComponent::BeginSwingTrace(FName InAttackId, const UAnimSequenceBase* SourceAnim)
{
	bSwingActive = true;
	++SwingGeneration;
	ActiveAttackId = InAttackId;
	ActiveTraceSourceAnim = SourceAnim;
	ActiveSampleCount = FMath::Clamp(BladeSamplePoints, 2, 12);
	HitActorsThisSwing.Empty();
	SampleBladePoints(PrevSampleLocations, ActiveSampleCount);
	if (AActor* Owner = GetOwner(); Owner && GetWorld())
	{
		if (const UCombatStateComponent* State = Owner->FindComponentByClass<UCombatStateComponent>())
		{
			if (State->FeedbackData)
			{
				const EPlayerWeaponType W = State->GetEquippedWeapon();
				const bool bHammer = (W == EPlayerWeaponType::WarHammer);
				const bool bAxe = (W == EPlayerWeaponType::BattleAxe);
				USoundBase* SwingSFX = (bHammer && State->FeedbackData->HammerWhooshSFX)
					? State->FeedbackData->HammerWhooshSFX.Get()
					: ((bAxe && State->FeedbackData->AxeWhooshSFX)
						? State->FeedbackData->AxeWhooshSFX.Get()
						: State->FeedbackData->KatanaWhooshSFX.Get());
				if (SwingSFX)
				{
					const float Pitch = bHammer ? FMath::FRandRange(0.90f, 1.00f)
						: (bAxe ? FMath::FRandRange(0.92f, 1.06f) : FMath::FRandRange(0.94f, 1.08f));
					UGameplayStatics::PlaySoundAtLocation(GetWorld(), SwingSFX, Owner->GetActorLocation(), 0.92f * State->SFXVolumeScale, Pitch);
				}

				// Real Paragon Cascade ribbon weapon trail!
				UParticleSystem* TrailFX = bHammer
					? (State->FeedbackData->HammerTrailFX ? State->FeedbackData->HammerTrailFX.Get() : State->FeedbackData->SwordTrailFX.Get())
					: State->FeedbackData->SwordTrailFX.Get();
				if (bEnableBladeTrail && TrailFX && CachedMesh.IsValid())
				{
					const FName AttachSock = CachedMesh->DoesSocketExist(BaseSocketName) ? BaseSocketName : FallbackHandSocket;
					if (!ActiveTrailComp || ActiveTrailComp->Template != TrailFX)
					{
						if (ActiveTrailComp)
						{
							ActiveTrailComp->DestroyComponent();
							ActiveTrailComp = nullptr;
						}
						ActiveTrailComp = UGameplayStatics::SpawnEmitterAttached(
							TrailFX,
							CachedMesh.Get(),
							AttachSock,
							FVector::ZeroVector,
							FRotator::ZeroRotator,
							EAttachLocation::SnapToTarget,
							/*bAutoDestroy=*/false);
					}
					if (ActiveTrailComp)
					{
						ActiveTrailComp->SetRelativeScale3D(bHammer ? FVector(0.55f) : FVector(0.85f));
						ActiveTrailComp->ActivateSystem(true);
					}
				}
			}
		}
	}
}

void UWeaponTraceComponent::EndSwingTrace(const UAnimSequenceBase* SourceAnim)
{
	// Prevent an interrupted previous combo montage's NotifyEnd from killing the newly started attack's trace.
	if (SourceAnim && ActiveTraceSourceAnim.IsValid() && SourceAnim != ActiveTraceSourceAnim.Get())
	{
		return;
	}
	bSwingActive = false;
	++SwingGeneration;
	ActiveAttackId = NAME_None;
	ActiveTraceSourceAnim.Reset();
	PrevSampleLocations.Reset();
	HitActorsThisSwing.Empty();
	if (ActiveTrailComp)
	{
		ActiveTrailComp->DeactivateSystem();
	}
}

void UWeaponTraceComponent::SampleBladePoints(TArray<FVector>& OutPoints, int32 SampleCount) const
{
	OutPoints.Reset();
	const int32 Count = FMath::Max(2, SampleCount);

	FVector BaseLoc = FVector::ZeroVector;
	FVector TipLoc = FVector::ZeroVector;

	USkeletalMeshComponent* MeshComp = CachedMesh.Get();
	if (MeshComp && MeshComp->DoesSocketExist(BaseSocketName) && MeshComp->DoesSocketExist(TipSocketName))
	{
		BaseLoc = MeshComp->GetSocketLocation(BaseSocketName);
		TipLoc = MeshComp->GetSocketLocation(TipSocketName);
		// Forgiving forward tip reach so blade swings visually skimming the torso always register cleanly.
		const FVector BladeDir = (TipLoc - BaseLoc).GetSafeNormal();
		if (!BladeDir.IsNearlyZero())
		{
			float ExtraReach = 18.0f;
			if (const AActor* Owner = GetOwner())
			{
				if (const UCombatStateComponent* State = Owner->FindComponentByClass<UCombatStateComponent>())
				{
					if (State->GetEquippedWeapon() == EPlayerWeaponType::WarHammer)
					{
						ExtraReach = 34.0f;
					}
					else if (State->GetEquippedWeapon() == EPlayerWeaponType::BattleAxe)
					{
						ExtraReach = 28.0f;
					}
				}
			}
			TipLoc += BladeDir * ExtraReach;
		}
	}
	else if (MeshComp && MeshComp->DoesSocketExist(FallbackHandSocket))
	{
		BaseLoc = MeshComp->GetSocketLocation(FallbackHandSocket);
		const FVector Fwd = GetOwner() ? GetOwner()->GetActorForwardVector() : FVector::ForwardVector;
		TipLoc = BaseLoc + Fwd * FallbackBladeLength;
	}
	else if (const AActor* Owner = GetOwner())
	{
		BaseLoc = Owner->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f);
		TipLoc = BaseLoc + Owner->GetActorForwardVector() * FallbackBladeLength;
	}

	for (int32 i = 0; i < Count; ++i)
	{
		const float Alpha = static_cast<float>(i) / static_cast<float>(Count - 1);
		OutPoints.Add(FMath::Lerp(BaseLoc, TipLoc, Alpha));
	}
}

void UWeaponTraceComponent::ProcessHits(const TArray<FHitResult>& Hits, const FVector& FallbackLoc, uint64 TickGeneration)
{
	TWeakObjectPtr<UWeaponTraceComponent> WeakThis(this);
	UWeaponTraceComponent* Self = WeakThis.Get();
	TWeakObjectPtr<AActor> WeakOwner(Self ? Self->GetOwner() : nullptr);
	if (!Self || !WeakOwner.IsValid() || !Self->bSwingActive || Self->SwingGeneration != TickGeneration)
	{
		return;
	}

	const FName SwingId = Self->ActiveAttackId;

	for (const FHitResult& Hit : Hits)
	{
		Self = WeakThis.Get();
		AActor* Owner = WeakOwner.Get();
		if (!Self || !Owner || !Self->bSwingActive || Self->SwingGeneration != TickGeneration)
		{
			return;
		}
		AActor* HitActor = Hit.GetActor();
		const TWeakObjectPtr<AActor> WeakHitActor(HitActor);
		if (!IsValid(HitActor) || HitActor == Owner || Self->HitActorsThisSwing.Contains(WeakHitActor))
		{
			continue;
		}
		Self->HitActorsThisSwing.Add(WeakHitActor);

		const FVector ImpactLoc = Hit.bBlockingHit ? FVector(Hit.ImpactPoint) : FallbackLoc;
		Self->OnBladeHitActor.Broadcast(HitActor, ImpactLoc, SwingId);

		Self = WeakThis.Get();
		Owner = WeakOwner.Get();
		HitActor = WeakHitActor.Get();
		if (!Self || !Owner || !IsValid(HitActor) ||
			!Self->bSwingActive || Self->SwingGeneration != TickGeneration)
		{
			return;
		}

		if (UCombatStateComponent* OwnerCombat = Owner->FindComponentByClass<UCombatStateComponent>())
		{
			OwnerCombat->DeliverBladeHitTo(HitActor, ImpactLoc, SwingId);
		}

		Self = WeakThis.Get();
		Owner = WeakOwner.Get();
		if (!Self || !Owner || !Self->bSwingActive || Self->SwingGeneration != TickGeneration)
		{
			return;
		}
	}
}

void UWeaponTraceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	TWeakObjectPtr<UWeaponTraceComponent> WeakThis(this);
	UWeaponTraceComponent* Self = WeakThis.Get();
	if (!Self || !Self->bSwingActive || !Self->GetWorld() || !Self->GetOwner())
	{
		return;
	}

	const uint64 TickGeneration = Self->SwingGeneration;
	TArray<FVector> CurrPoints;
	Self->SampleBladePoints(CurrPoints, Self->ActiveSampleCount);
	Self = WeakThis.Get();
	if (!Self || !Self->bSwingActive || Self->SwingGeneration != TickGeneration)
	{
		return;
	}
	if (Self->PrevSampleLocations.Num() != CurrPoints.Num())
	{
		Self->PrevSampleLocations = CurrPoints;
		return;
	}

	TWeakObjectPtr<AActor> WeakOwner(Self->GetOwner());
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(AshboundBladeSweep), false, WeakOwner.Get());
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_Pawn);

	const bool bDrawDebug = UCombatDebugSubsystem::IsDebugEnabled();
	if (bDrawDebug && Self->bEnableBladeTrail && CurrPoints.Num() >= 3)
	{
		const APawn* OwnerPawn = Cast<APawn>(WeakOwner.Get());
		const bool bIsPlayer = OwnerPawn && OwnerPawn->IsPlayerControlled();
		const bool bIsPerilous = (Self->ActiveAttackId == FName(TEXT("Boss_PerilousThrust")) || Self->ActiveAttackId == FName(TEXT("Boss_PerilousSweep")));

		const FColor EdgeColor = bIsPlayer
			? FColor(238, 242, 248)
			: (bIsPerilous ? FColor(255, 58, 42) : FColor(255, 206, 128));

		const int32 TipIdx = CurrPoints.Num() - 1;
		const float MaxTrailJumpSq = FMath::Square(140.0f);
		if (FVector::DistSquared(Self->PrevSampleLocations[TipIdx], CurrPoints[TipIdx]) <= MaxTrailJumpSq)
		{
			if (UWorld* World = Self->GetWorld())
			{
				DrawDebugLine(World, Self->PrevSampleLocations[TipIdx], CurrPoints[TipIdx], EdgeColor, false, 0.065f, 0, 2.2f);
			}
		}
	}

	// Sweep temporal sample paths (prev[i] -> curr[i])
	for (int32 i = 0; i < CurrPoints.Num(); ++i)
	{
		Self = WeakThis.Get();
		if (!Self || !Self->bSwingActive || Self->SwingGeneration != TickGeneration || !Self->GetWorld())
		{
			return;
		}
		const FVector& Start = Self->PrevSampleLocations[i];
		const FVector& End = CurrPoints[i];
		if (bDrawDebug)
		{
			DrawDebugLine(Self->GetWorld(), Start, End, FColor::Red, false, 0.25f, 0, 1.5f);
		}
		TArray<FHitResult> Hits;
		if (Self->GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(Self->TraceRadius), QueryParams))
		{
			Self->ProcessHits(Hits, End, TickGeneration);
			Self = WeakThis.Get();
			if (!Self || !Self->bSwingActive || Self->SwingGeneration != TickGeneration)
			{
				return;
			}
		}
	}

	// Sweep along blade length AND slightly lower torso height so high slashes don't skim harmlessly over the capsule.
	for (int32 i = 0; i + 1 < CurrPoints.Num(); ++i)
	{
		Self = WeakThis.Get();
		if (!Self || !Self->bSwingActive || Self->SwingGeneration != TickGeneration || !Self->GetWorld())
		{
			return;
		}
		TArray<FHitResult> Hits;
		if (Self->GetWorld()->SweepMultiByObjectType(Hits, CurrPoints[i], CurrPoints[i + 1], FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(Self->TraceRadius), QueryParams))
		{
			Self->ProcessHits(Hits, (CurrPoints[i] + CurrPoints[i + 1]) * 0.5f, TickGeneration);
			Self = WeakThis.Get();
			if (!Self || !Self->bSwingActive || Self->SwingGeneration != TickGeneration)
			{
				return;
			}
		}
		// Torso-level vertical thickness check (22cm below blade plane)
		const FVector DownOffset(0.0f, 0.0f, 22.0f);
		if (Self->GetWorld()->SweepMultiByObjectType(Hits, CurrPoints[i] - DownOffset, CurrPoints[i + 1] - DownOffset, FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(Self->TraceRadius * 0.85f), QueryParams))
		{
			Self->ProcessHits(Hits, (CurrPoints[i] + CurrPoints[i + 1]) * 0.5f - DownOffset, TickGeneration);
			Self = WeakThis.Get();
			if (!Self || !Self->bSwingActive || Self->SwingGeneration != TickGeneration)
			{
				return;
			}
		}
	}

	Self = WeakThis.Get();
	if (Self && Self->bSwingActive && Self->SwingGeneration == TickGeneration)
	{
		Self->PrevSampleLocations = MoveTemp(CurrPoints);
	}
}
