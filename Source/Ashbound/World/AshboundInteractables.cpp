#include "World/AshboundInteractables.h"
#include "AshboundCharacter.h"
#include "AshboundPlayerController.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Mount/AshboundHorseMount.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

namespace AshboundInteractUtil
{
	static UCombatFeedbackDataAsset* GetFeedback(const AAshboundCharacter* PlayerChar)
	{
		if (PlayerChar && PlayerChar->GetCombatStateComponent())
		{
			return PlayerChar->GetCombatStateComponent()->FeedbackData.Get();
		}
		return nullptr;
	}
}

// ======================= AAshboundInteractiveBell =======================
AAshboundInteractiveBell::AAshboundInteractiveBell()
{
	PrimaryActorTick.bCanEverTick = true;

	InteractSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractSphere"));
	SetRootComponent(InteractSphere);
	InteractSphere->InitSphereRadius(340.0f);
	InteractSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	BellMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BellMesh"));
	BellMesh->SetupAttachment(InteractSphere);
	BellMesh->SetCollisionProfileName(TEXT("BlockAll"));
	BellMesh->SetRelativeScale3D(FVector(1.85f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BellAsset(TEXT("/Game/CustomAssets/Bells_01/SM_Bell_01_N1.SM_Bell_01_N1"));
	if (BellAsset.Succeeded())
	{
		BellMesh->SetStaticMesh(BellAsset.Object);
	}

	BellGlow = CreateDefaultSubobject<UPointLightComponent>(TEXT("BellGlow"));
	BellGlow->SetupAttachment(InteractSphere);
	BellGlow->SetRelativeLocation(FVector(0.0f, 0.0f, 140.0f));
	BellGlow->SetLightColor(FLinearColor(0.98f, 0.72f, 0.30f));
	BellGlow->SetIntensityUnits(ELightUnits::Candelas);
	BellGlow->SetIntensity(1.8f);
	BellGlow->SetAttenuationRadius(680.0f);
	BellGlow->SetSoftSourceRadius(55.0f);
	BellGlow->SetSpecularScale(0.0f);
	BellGlow->SetCastShadows(false);

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Embers(TEXT("/Game/Ashbound/VFX/NS_AshEmbers.NS_AshEmbers"));
	if (Embers.Succeeded()) { EmberVFX = Embers.Object; }
}

void AAshboundInteractiveBell::BeginPlay()
{
	Super::BeginPlay();
	BaseBellRot = BellMesh ? BellMesh->GetRelativeRotation() : FRotator::ZeroRotator;
	if (InteractSphere) { InteractSphere->SetSphereRadius(InteractionRadius); }
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().SetTimerForNextTick([this]()
		{
			if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr))
			{
				bHasBeenRung = !BellId.IsNone() && PC->HasRungBell(BellId);
				if (BellGlow)
				{
					BellGlow->SetIntensity(bHasBeenRung ? 3.2f : 1.8f);
				}
			}
			bPersistenceStateReady = true;
		});
	}
}

void AAshboundInteractiveBell::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	CooldownTimer = FMath::Max(0.0f, CooldownTimer - DeltaSeconds);
	if (SwingTimer > 0.0f && BellMesh)
	{
		SwingTimer = FMath::Max(0.0f, SwingTimer - DeltaSeconds);
		const float Alpha = SwingTimer / SwingDuration;
		const float Sway = FMath::Sin((1.0f - Alpha) * 18.0f) * 14.0f * Alpha;
		BellMesh->SetRelativeRotation(BaseBellRot + FRotator(Sway, 0.0f, Sway * 0.25f));
		if (BellGlow)
		{
			BellGlow->SetIntensity(FMath::Lerp(bHasBeenRung ? 3.2f : 1.8f, 7.5f, Alpha));
		}
	}
}

bool AAshboundInteractiveBell::CanInteract(const AActor* PlayerActor) const
{
	if (!bPersistenceStateReady || !IsValid(PlayerActor) || CooldownTimer > 0.0f) { return false; }
	return FVector::Dist(PlayerActor->GetActorLocation(), GetActorLocation()) <= InteractionRadius;
}

void AAshboundInteractiveBell::TollBell(AAshboundCharacter* PlayerChar)
{
	if (!bPersistenceStateReady || !PlayerChar || !GetWorld() || CooldownTimer > 0.0f) { return; }
	CooldownTimer = 3.2f;
	SwingTimer = SwingDuration;

	// Resonant chime SFX + golden ember shockwave + light camera shake
	if (UCombatFeedbackDataAsset* FB = AshboundInteractUtil::GetFeedback(PlayerChar))
	{
		if (USoundBase* SFX = FB->DeflectClangSFX ? FB->DeflectClangSFX.Get() : FB->LevelUpSFX.Get())
		{
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), SFX, GetActorLocation() + FVector(0, 0, 120), 1.35f, 0.42f);
		}
		if (FB->HeavyHitCameraShake)
		{
			if (APlayerController* PC = Cast<APlayerController>(PlayerChar->GetController()))
			{
				PC->ClientStartCameraShake(FB->HeavyHitCameraShake, 0.55f);
			}
		}
	}
	if (EmberVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), EmberVFX, GetActorLocation() + FVector(0, 0, 120), FRotator::ZeroRotator, FVector(1.8f));
	}
	if (UPostureComponent* P = PlayerChar->GetPostureComponent())
	{
		// Reward every toll with instant stamina/posture calm!
		P->ClearPostureBreak();
	}
	if (!bHasBeenRung)
	{
		bHasBeenRung = true;
		PlayerChar->AddAshRunes(FirstTollAsh);
		if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(PlayerChar->GetController()))
		{
			if (!BellId.IsNone()) { PC->MarkBellRung(BellId); }
			PC->ShowWorldNotice(
				BellDisplayName.IsEmpty() ? FText::FromString(TEXT("SANCTUARY BELL TOLLED")) : BellDisplayName,
				FText::FromString(FString::Printf(TEXT("Resonance sweeps the ashlands. +%d Ash • Stance calmed."), FirstTollAsh)));
		}
	}
}

// ======================= AAshboundSignalBrazier =======================
AAshboundSignalBrazier::AAshboundSignalBrazier()
{
	PrimaryActorTick.bCanEverTick = true;

	InteractSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractSphere"));
	SetRootComponent(InteractSphere);
	InteractSphere->InitSphereRadius(290.0f);
	InteractSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	BrazierMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BrazierMesh"));
	BrazierMesh->SetupAttachment(InteractSphere);
	BrazierMesh->SetCollisionProfileName(TEXT("BlockAll"));
	BrazierMesh->SetRelativeScale3D(FVector(0.85f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FurnaceAsset(TEXT("/Game/Meshes/Furnace/SM_Furnace_Low.SM_Furnace_Low"));
	if (FurnaceAsset.Succeeded()) { BrazierMesh->SetStaticMesh(FurnaceAsset.Object); }

	FlameVFXComp = CreateDefaultSubobject<UNiagaraComponent>(TEXT("FlameVFXComp"));
	FlameVFXComp->SetupAttachment(InteractSphere);
	FlameVFXComp->SetRelativeLocation(FVector(0.0f, 0.0f, 82.0f));
	FlameVFXComp->SetRelativeScale3D(FVector(1.05f));
	FlameVFXComp->bAutoActivate = false;
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FlameAsset(TEXT("/Game/Ashbound/VFX/NS_FlameVent.NS_FlameVent"));
	if (FlameAsset.Succeeded()) { FlameVFXComp->SetAsset(FlameAsset.Object); }

	FlameLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlameLight"));
	FlameLight->SetupAttachment(InteractSphere);
	FlameLight->SetRelativeLocation(FVector(0.0f, 0.0f, 155.0f));
	FlameLight->SetLightColor(FLinearColor(1.0f, 0.42f, 0.10f));
	FlameLight->SetIntensityUnits(ELightUnits::Candelas);
	FlameLight->SetIntensity(0.0f);
	FlameLight->SetAttenuationRadius(1100.0f);
	FlameLight->SetSoftSourceRadius(55.0f);
	FlameLight->SetSpecularScale(0.0f);
	FlameLight->SetCastShadows(false);
}

void AAshboundSignalBrazier::BeginPlay()
{
	Super::BeginPlay();
	if (InteractSphere) { InteractSphere->SetSphereRadius(InteractionRadius); }
	ApplyLitVisuals(false);
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().SetTimerForNextTick([this]()
		{
			if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr))
			{
				if (!BrazierId.IsNone() && PC->HasLitBrazier(BrazierId))
				{
					bIsLit = true;
					ApplyLitVisuals(true);
				}
			}
			bPersistenceStateReady = true;
		});
	}
}

void AAshboundSignalBrazier::ApplyLitVisuals(bool bLit)
{
	if (FlameVFXComp)
	{
		FlameVFXComp->SetVisibility(bLit);
		FlameVFXComp->SetHiddenInGame(!bLit);
		if (bLit) { FlameVFXComp->Activate(true); } else { FlameVFXComp->Deactivate(); }
	}
	if (FlameLight)
	{
		FlameLight->SetIntensity(bLit ? 3.4f : 0.0f);
	}
}

void AAshboundSignalBrazier::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bIsLit && FlameLight)
	{
		FlickerClock += DeltaSeconds;
		const float F = 0.90f + 0.10f * FMath::Sin(FlickerClock * 6.5f) + 0.05f * FMath::Cos(FlickerClock * 11.3f);
		FlameLight->SetIntensity(3.4f * F);
	}
}

bool AAshboundSignalBrazier::CanInteract(const AActor* PlayerActor) const
{
	return bPersistenceStateReady && !bIsLit && IsValid(PlayerActor) && FVector::Dist(PlayerActor->GetActorLocation(), GetActorLocation()) <= InteractionRadius;
}

void AAshboundSignalBrazier::Ignite(AAshboundCharacter* PlayerChar)
{
	if (!bPersistenceStateReady || bIsLit || !PlayerChar || !GetWorld()) { return; }
	bIsLit = true;
	ApplyLitVisuals(true);
	PlayerChar->AddAshRunes(IgniteAsh);

	if (UCombatFeedbackDataAsset* FB = AshboundInteractUtil::GetFeedback(PlayerChar))
	{
		if (USoundBase* SFX = FB->LevelUpSFX ? FB->LevelUpSFX.Get() : FB->HammerImpactSFX.Get())
		{
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), SFX, GetActorLocation() + FVector(0, 0, 120), 1.0f, 0.85f);
		}
	}
	if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(PlayerChar->GetController()))
	{
		if (!BrazierId.IsNone()) { PC->MarkBrazierLit(BrazierId); }
		PC->ShowWorldNotice(
			BrazierDisplayName.IsEmpty() ? FText::FromString(TEXT("SIGNAL BRAZIER LIT")) : BrazierDisplayName,
			FText::FromString(FString::Printf(TEXT("A beacon cuts through the dusk. +%d Ash."), IgniteAsh)));
	}
}

// ======================= AAshboundBreakableProp =======================
AAshboundBreakableProp::AAshboundBreakableProp()
{
	PrimaryActorTick.bCanEverTick = false;

	PropMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PropMesh"));
	SetRootComponent(PropMesh);
	PropMesh->SetCollisionProfileName(TEXT("BlockAll"));
	PropMesh->SetCollisionObjectType(ECC_WorldDynamic);
	PropMesh->SetGenerateOverlapEvents(true);
	PropMesh->SetMobility(EComponentMobility::Movable);

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Dust(TEXT("/Game/Ashbound/VFX/NS_DodgeDust.NS_DodgeDust"));
	if (Dust.Succeeded()) { DustVFX = Dust.Object; }
}

void AAshboundBreakableProp::BeginPlay()
{
	Super::BeginPlay();
}

void AAshboundBreakableProp::Shatter(AActor* Breaker, const FVector& ImpactDir)
{
	if (bBroken || !GetWorld()) { return; }
	bBroken = true;

	const FVector Loc = GetActorLocation() + FVector(0.0f, 0.0f, 42.0f);
	if (PropMesh)
	{
		PropMesh->SetHiddenInGame(true, true);
		PropMesh->SetVisibility(false, true);
		PropMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (DustVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), DustVFX, Loc, ImpactDir.Rotation(), FVector(1.55f));
	}

	AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(Breaker);
	if (!PlayerChar)
	{
		if (AAshboundHorseMount* Horse = Cast<AAshboundHorseMount>(Breaker))
		{
			PlayerChar = Horse->GetRider();
		}
	}
	if (PlayerChar)
	{
		if (AshDrop > 0) { PlayerChar->AddAshRunes(AshDrop); }
		if (UCombatFeedbackDataAsset* FB = AshboundInteractUtil::GetFeedback(PlayerChar))
		{
			if (USoundBase* SFX = FB->FootstepWoodSFX ? FB->FootstepWoodSFX.Get() : FB->BlockThudSFX.Get())
			{
				UGameplayStatics::PlaySoundAtLocation(GetWorld(), SFX, Loc, 1.15f, FMath::FRandRange(0.75f, 1.05f));
			}
		}
	}
}

void AAshboundBreakableProp::RestoreProp()
{
	bBroken = false;
	if (PropMesh)
	{
		PropMesh->SetHiddenInGame(false, true);
		PropMesh->SetVisibility(true, true);
		PropMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
}

// ======================= AAshboundSpiritSpring =======================
AAshboundSpiritSpring::AAshboundSpiritSpring()
{
	PrimaryActorTick.bCanEverTick = true;

	TriggerSphere = CreateDefaultSubobject<USphereComponent>(TEXT("TriggerSphere"));
	SetRootComponent(TriggerSphere);
	TriggerSphere->InitSphereRadius(310.0f);
	TriggerSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	RingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RingMesh"));
	RingMesh->SetupAttachment(TriggerSphere);
	RingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RingMesh->SetCastShadow(false);
	RingMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 16.0f));
	RingMesh->SetRelativeScale3D(FVector(5.4f, 5.4f, 1.0f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneMesh.Succeeded()) { RingMesh->SetStaticMesh(PlaneMesh.Object); }

	WindVFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("WindVFX"));
	WindVFX->SetupAttachment(TriggerSphere);
	WindVFX->SetRelativeLocation(FVector(0.0f, 0.0f, 20.0f));
	WindVFX->SetRelativeScale3D(FVector(2.8f, 2.8f, 7.5f));
	if (WindVFX)
	{
		WindVFX->bAutoActivate = false;
		WindVFX->SetAsset(nullptr);
	}

	SpringLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("SpringLight"));
	SpringLight->SetupAttachment(TriggerSphere);
	SpringLight->SetRelativeLocation(FVector(0.0f, 0.0f, 140.0f));
	SpringLight->SetLightColor(FLinearColor(0.24f, 0.92f, 0.78f));
	SpringLight->SetIntensityUnits(ELightUnits::Candelas);
	SpringLight->SetIntensity(2.6f);
	SpringLight->SetAttenuationRadius(720.0f);
	SpringLight->SetSoftSourceRadius(55.0f);
	SpringLight->SetSpecularScale(0.0f);
	SpringLight->SetCastShadows(false);

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Burst(TEXT("/Game/Ashbound/VFX/NS_AshEmbers.NS_AshEmbers"));
	if (Burst.Succeeded()) { LaunchVFX = Burst.Object; }
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RingMatFinder(TEXT("/Game/Ashbound/Materials/M_SpiritSpringRing.M_SpiritSpringRing"));
	if (RingMatFinder.Succeeded()) { RingMaterial = RingMatFinder.Object; }
}

void AAshboundSpiritSpring::BeginPlay()
{
	Super::BeginPlay();
	if (TriggerSphere) { TriggerSphere->SetSphereRadius(SpringRadius); }
	if (RingMesh)
	{
		// Align the wind-sigil ring flush with the hillside slope; hide if trace misses or material is missing.
		bool bAligned = false;
		if (GetWorld())
		{
			FHitResult Hit;
			FCollisionQueryParams QP(SCENE_QUERY_STAT(SpiritSpringSlope), false, this);
			const FVector Base = GetActorLocation();
			if (GetWorld()->LineTraceSingleByChannel(Hit, Base + FVector(0, 0, 200), Base - FVector(0, 0, 260), ECC_WorldStatic, QP) && Hit.ImpactNormal.Z > 0.4f)
			{
				const FRotator SlopeRot = FRotationMatrix::MakeFromZ(Hit.ImpactNormal).Rotator();
				RingMesh->SetWorldLocationAndRotation(Hit.ImpactPoint + Hit.ImpactNormal * 22.0f, SlopeRot);
				bAligned = true;
			}
		}
		if (bAligned && RingMaterial)
		{
			RingMesh->SetMaterial(0, RingMaterial);
			RingMesh->SetVisibility(true);
			RingMesh->SetHiddenInGame(false);
		}
		else
		{
			// Never fall back to UE's opaque white BasicShapeMaterial pancake!
			RingMesh->SetVisibility(false);
			RingMesh->SetHiddenInGame(true);
		}
	}
}

void AAshboundSpiritSpring::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PulseClock += DeltaSeconds;
	if (SpringLight)
	{
		SpringLight->SetIntensity(2.4f + 0.65f * FMath::Sin(PulseClock * 3.4f));
	}
	if (RingMesh && RingMesh->IsVisible())
	{
		const float S = 5.2f + 0.45f * FMath::Sin(PulseClock * 2.8f);
		RingMesh->SetRelativeScale3D(FVector(S, S, 1.0f));
	}
}

bool AAshboundSpiritSpring::IsActorInside(const AActor* Actor) const
{
	if (!IsValid(Actor)) { return false; }
	const float Dist2D = FVector::Dist2D(Actor->GetActorLocation(), GetActorLocation());
	const float DZ = FMath::Abs(Actor->GetActorLocation().Z - GetActorLocation().Z);
	return Dist2D <= SpringRadius && DZ <= 420.0f;
}

bool AAshboundSpiritSpring::TryLaunchActor(AActor* Actor)
{
	if (!IsActorInside(Actor) || !GetWorld()) { return false; }
	const double Now = GetWorld()->GetTimeSeconds();
	if ((Now - LastLaunchWorldTime) < 0.55) { return false; }
	bool bLaunched = false;
	if (AAshboundHorseMount* Horse = Cast<AAshboundHorseMount>(Actor))
	{
		Horse->LaunchFromSpiritSpring(LaunchVelocityZ);
		bLaunched = true;
	}
	else if (ACharacter* Ch = Cast<ACharacter>(Actor))
	{
		Ch->LaunchCharacter(FVector(Ch->GetVelocity().X * 0.2f, Ch->GetVelocity().Y * 0.2f, LaunchVelocityZ * 0.72f), false, true);
		bLaunched = true;
	}
	if (!bLaunched) { return false; }
	LastLaunchWorldTime = Now;
	if (LaunchVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), LaunchVFX, GetActorLocation() + FVector(0, 0, 60), FRotator::ZeroRotator, FVector(2.2f));
	}
	return true;
}

// ======================= AAshboundLoreStone =======================
AAshboundLoreStone::AAshboundLoreStone()
{
	PrimaryActorTick.bCanEverTick = false;

	InteractSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractSphere"));
	SetRootComponent(InteractSphere);
	InteractSphere->InitSphereRadius(260.0f);
	InteractSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	TabletMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TabletMesh"));
	TabletMesh->SetupAttachment(InteractSphere);
	TabletMesh->SetCollisionProfileName(TEXT("BlockAll"));
	TabletMesh->SetRelativeScale3D(FVector(1.2f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> GraveAsset(TEXT("/Game/Megascans/3D_Assets/GraveA/SM_GraveA_00.SM_GraveA_00"));
	if (GraveAsset.Succeeded()) { TabletMesh->SetStaticMesh(GraveAsset.Object); }

	RuneLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("RuneLight"));
	RuneLight->SetupAttachment(InteractSphere);
	RuneLight->SetRelativeLocation(FVector(0.0f, 0.0f, 95.0f));
	RuneLight->SetLightColor(FLinearColor(0.68f, 0.80f, 1.0f));
	RuneLight->SetIntensity(680.0f);
	RuneLight->SetAttenuationRadius(420.0f);
	RuneLight->SetCastShadows(false);
}

void AAshboundLoreStone::BeginPlay()
{
	Super::BeginPlay();
	if (InteractSphere) { InteractSphere->SetSphereRadius(InteractionRadius); }
}

bool AAshboundLoreStone::CanInteract(const AActor* PlayerActor) const
{
	return IsValid(PlayerActor) && FVector::Dist(PlayerActor->GetActorLocation(), GetActorLocation()) <= InteractionRadius;
}

void AAshboundLoreStone::ReadLore(AAshboundCharacter* PlayerChar)
{
	if (!PlayerChar) { return; }
	if (!bReadOnce)
	{
		bReadOnce = true;
		PlayerChar->AddAshRunes(FirstReadAsh);
	}
	if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(PlayerChar->GetController()))
	{
		PC->ShowWorldNotice(
			Title.IsEmpty() ? FText::FromString(TEXT("CARVED MONOLITH")) : Title,
			LoreBody);
	}
}
