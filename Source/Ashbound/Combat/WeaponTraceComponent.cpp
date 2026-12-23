#include "Combat/WeaponTraceComponent.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/CombatDebugSubsystem.h"
#include "Combat/PostureComponent.h"
#include "AI/AshboundCreatureBoss.h"
#include "World/AshboundInteractables.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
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

void UWeaponTraceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ActiveTrailComp)
	{
		ActiveTrailComp->Deactivate();
		ActiveTrailComp->DestroyComponent();
		ActiveTrailComp = nullptr;
	}
	Super::EndPlay(EndPlayReason);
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
		UE_LOG(LogAshbound, Display, TEXT("%s"), *Msg);
	}
}

void UWeaponTraceComponent::SetActiveWeaponMesh(UStaticMeshComponent* InWeaponMesh)
{
	ActiveWeaponMesh = InWeaponMesh;
}

void UWeaponTraceComponent::BeginSwingTrace(FName InAttackId, const UAnimSequenceBase* SourceAnim)
{
	bSwingActive = true;
	bClankedThisSwing = false;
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
					const float Pitch = bHammer ? FMath::FRandRange(0.94f, 1.02f)
						: (bAxe ? FMath::FRandRange(0.95f, 1.04f) : FMath::FRandRange(0.95f, 1.06f));
					UGameplayStatics::PlaySoundAtLocation(
						GetWorld(),
						SwingSFX,
						Owner->GetActorLocation(),
						(bHammer ? 1.15f : (bAxe ? 1.05f : 0.98f)) * State->SFXVolumeScale,
						Pitch,
						0.0f,
						State->FeedbackData->CombatAttenuation.Get());
				}
				// Very restrained studio vocal breath strictly on charged/signature swings (never spam on light swings!).
				if (State->FeedbackData->SwingEffortSFX)
				{
					const FString Aid = InAttackId.ToString();
					const bool bHeavyEffort = Aid.Contains(TEXT("Charge")) || Aid.Contains(TEXT("Whirlwind")) || Aid.Contains(TEXT("Aerial")) || Aid.Contains(TEXT("Cleaver"));
					if (bHeavyEffort && FMath::FRand() < 0.45f)
					{
						UGameplayStatics::PlaySoundAtLocation(
							GetWorld(),
							State->FeedbackData->SwingEffortSFX,
							Owner->GetActorLocation(),
							0.22f * State->SFXVolumeScale,
							FMath::FRandRange(0.94f, 1.03f),
							0.0f,
							State->FeedbackData->CombatAttenuation.Get());
					}
				}

				// Pure Niagara weapon trail attached directly to the active weapon mesh (or sword socket)
				UNiagaraSystem* TrailFX = bHammer
					? (State->FeedbackData->HammerTrailVFX ? State->FeedbackData->HammerTrailVFX.Get() : State->FeedbackData->SwordTrailVFX.Get())
					: State->FeedbackData->SwordTrailVFX.Get();
				USceneComponent* AttachComp = ActiveWeaponMesh.IsValid() ? static_cast<USceneComponent*>(ActiveWeaponMesh.Get()) : static_cast<USceneComponent*>(CachedMesh.Get());
				if (bEnableBladeTrail && TrailFX && AttachComp)
				{
					const FName AttachSock = AttachComp->DoesSocketExist(BaseSocketName)
						? BaseSocketName
						: (AttachComp->DoesSocketExist(FallbackHandSocket) ? FallbackHandSocket : NAME_None);
					if (!ActiveTrailComp || ActiveTrailComp->GetAsset() != TrailFX || ActiveTrailComp->GetAttachParent() != AttachComp)
					{
						if (ActiveTrailComp)
						{
							ActiveTrailComp->DestroyComponent();
							ActiveTrailComp = nullptr;
						}
						ActiveTrailComp = UNiagaraFunctionLibrary::SpawnSystemAttached(
							TrailFX,
							AttachComp,
							AttachSock,
							FVector::ZeroVector,
							FRotator::ZeroRotator,
							EAttachLocation::SnapToTarget,
							/*bAutoDestroy=*/false,
							/*bAutoActivate=*/false);
					}
					if (ActiveTrailComp)
					{
						ActiveTrailComp->SetRelativeScale3D(bHammer ? FVector(0.50f) : (bAxe ? FVector(0.46f) : FVector(0.42f)));
						ActiveTrailComp->Activate(true);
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
	bClankedThisSwing = false;
	++SwingGeneration;
	ActiveAttackId = NAME_None;
	ActiveTraceSourceAnim.Reset();
	PrevSampleLocations.Reset();
	HitActorsThisSwing.Empty();
	if (ActiveTrailComp)
	{
		ActiveTrailComp->Deactivate();
	}
}

void UWeaponTraceComponent::SampleBladePoints(TArray<FVector>& OutPoints, int32 SampleCount) const
{
	OutPoints.Reset();
	const int32 Count = FMath::Max(2, SampleCount);

	FVector BaseLoc = FVector::ZeroVector;
	FVector TipLoc = FVector::ZeroVector;

	USkeletalMeshComponent* MeshComp = CachedMesh.Get();
	UStaticMeshComponent* WeaponSMComp = ActiveWeaponMesh.Get();
	if (WeaponSMComp && WeaponSMComp->IsVisible() && !WeaponSMComp->bHiddenInGame)
	{
		// Prefer dedicated sockets authored directly on SM_AshboundWarHammer / SM_AshboundBattleAxe!
		if (WeaponSMComp->DoesSocketExist(BaseSocketName) && WeaponSMComp->DoesSocketExist(TipSocketName))
		{
			BaseLoc = WeaponSMComp->GetSocketLocation(BaseSocketName);
			TipLoc = WeaponSMComp->GetSocketLocation(TipSocketName);
		}
		else
		{
			// Exact geometric fallback derived from the static mesh's local bounds along its Z haft axis.
			const FBoxSphereBounds Bounds = WeaponSMComp->CalcBounds(FTransform::Identity);
			const FTransform& WT = WeaponSMComp->GetComponentTransform();
			const float LocalBaseZ = Bounds.Origin.Z - Bounds.BoxExtent.Z * 0.45f;
			const float LocalTipZ = Bounds.Origin.Z + Bounds.BoxExtent.Z;
			BaseLoc = WT.TransformPosition(FVector(Bounds.Origin.X, Bounds.Origin.Y, LocalBaseZ));
			TipLoc = WT.TransformPosition(FVector(Bounds.Origin.X, Bounds.Origin.Y, LocalTipZ));
		}
	}
	else if (MeshComp && MeshComp->DoesSocketExist(BaseSocketName) && MeshComp->DoesSocketExist(TipSocketName))
	{
		BaseLoc = MeshComp->GetSocketLocation(BaseSocketName);
		TipLoc = MeshComp->GetSocketLocation(TipSocketName);
		const FVector BladeDir = (TipLoc - BaseLoc).GetSafeNormal();
		if (!BladeDir.IsNearlyZero())
		{
			TipLoc += BladeDir * 18.0f;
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
		// Allow player swings to shatter breakable crates/barrels/hay bales immediately!
		if (AAshboundBreakableProp* Breakable = Cast<AAshboundBreakableProp>(HitActor))
		{
			if (!Breakable->IsBroken() && UCombatStateComponent::IsPlayerFactionActor(Owner))
			{
				Self->HitActorsThisSwing.Add(WeakHitActor);
				Breakable->Shatter(Owner, Owner->GetActorForwardVector());
			}
			continue;
		}
		// Allow player swings to damage Ashwing Drake, Vexis Broodweaver & Dire Wolves!
		if (AAshboundCreatureBoss* Creature = Cast<AAshboundCreatureBoss>(HitActor))
		{
			if (Creature->IsCreatureAlive() && UCombatStateComponent::IsPlayerFactionActor(Owner))
			{
				Self->HitActorsThisSwing.Add(WeakHitActor);
				const FVector ImpactLoc = Hit.bBlockingHit ? FVector(Hit.ImpactPoint) : FallbackLoc;
				float Dmg = 30.0f;
				float PostDmg = 24.0f;
				if (const UCombatStateComponent* OwnerCS = Owner->FindComponentByClass<UCombatStateComponent>())
				{
					Dmg *= OwnerCS->GetWeaponDamageMultiplier() * OwnerCS->GetStrengthMultiplier();
					PostDmg *= OwnerCS->GetWeaponPostureMultiplier();
				}
				Creature->ReceiveCreatureDamage(Owner, Dmg, PostDmg, ImpactLoc);
			}
			continue;
		}
		// Faction check: enemies never damage other enemies!
		if (!UCombatStateComponent::AreActorsHostile(Owner, HitActor))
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
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	// Wall-clank check: reject player swings slicing through vertical stone walls/columns (current blade + temporal tip sweep!).
	if (!Self->bClankedThisSwing && CurrPoints.Num() >= 2 && WeakOwner.IsValid())
	{
		if (const UCombatStateComponent* OwnerCombatConst = WeakOwner->FindComponentByClass<UCombatStateComponent>();
			OwnerCombatConst && OwnerCombatConst->IsPlayerFactionActor(WeakOwner.Get()))
		{
			FHitResult WallHit;
			FCollisionQueryParams WallParams(SCENE_QUERY_STAT(AshboundWallClank), false, WeakOwner.Get());
			if (UWorld* World = Self->GetWorld())
			{
				const ECollisionChannel WallChannels[] = { ECC_WorldStatic, ECC_WorldDynamic };
				bool bHitWall = false;
				for (const ECollisionChannel WallChannel : WallChannels)
				{
					bHitWall = World->SweepSingleByChannel(WallHit, CurrPoints[0], CurrPoints.Last(), FQuat::Identity, WallChannel, FCollisionShape::MakeSphere(8.0f), WallParams);
					if (!bHitWall && Self->PrevSampleLocations.Num() == CurrPoints.Num())
					{
						bHitWall = World->SweepSingleByChannel(WallHit, Self->PrevSampleLocations.Last(), CurrPoints.Last(), FQuat::Identity, WallChannel, FCollisionShape::MakeSphere(8.0f), WallParams);
					}
					if (bHitWall)
					{
						break;
					}
				}
				if (bHitWall)
				{
					AActor* WallActor = WallHit.GetActor();
					const bool bIsCombatant = WallActor && (WallActor->FindComponentByClass<UPostureComponent>() != nullptr || Cast<AAshboundBreakableProp>(WallActor) != nullptr);
					if (!bIsCombatant && FMath::Abs(WallHit.ImpactNormal.Z) < 0.65f)
					{
						Self->bClankedThisSwing = true;
						Self->bSwingActive = false;
						++Self->SwingGeneration;
						if (Self->ActiveTrailComp)
						{
							Self->ActiveTrailComp->Deactivate();
						}
						const FVector ClankPt = WallHit.ImpactPoint;
						const FVector ClankNrm = WallHit.ImpactNormal;
						Self->OnWeaponClankedWall.Broadcast(ClankPt, ClankNrm);
						if (AActor* Owner = WeakOwner.Get())
						{
							if (UCombatStateComponent* OwnerCombat = Owner->FindComponentByClass<UCombatStateComponent>())
							{
								OwnerCombat->HandleWallClank(ClankPt, ClankNrm);
							}
						}
						return;
					}
				}
			}
		}
	}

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
