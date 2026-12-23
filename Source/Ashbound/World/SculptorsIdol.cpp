#include "World/SculptorsIdol.h"
#include "World/AshboundWorldSubsystem.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "UObject/ConstructorHelpers.h"
#include "AshboundCharacter.h"
#include "AshboundPlayerController.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/PostureComponent.h"
#include "Combat/AshboundCombatInterfaces.h"
#include "Components/ProstheticComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"

ASculptorsIdol::ASculptorsIdol()
{
	PrimaryActorTick.bCanEverTick = true;

	TriggerSphere = CreateDefaultSubobject<USphereComponent>(TEXT("TriggerSphere"));
	TriggerSphere->InitSphereRadius(InteractionRadius);
	TriggerSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	RootComponent = TriggerSphere;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> LanternFinder(TEXT("/Game/Meshes/Lantern/SM_ManMade_Lantern_01.SM_ManMade_Lantern_01"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> EmberMatFinder(TEXT("/Game/Ashbound/Materials/M_IdolEmber.M_IdolEmber"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> EmberVFXFinder(TEXT("/Game/Ashbound/VFX/NS_AshEmbers.NS_AshEmbers"));

	IdolBaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("IdolBaseMesh"));
	IdolBaseMesh->SetupAttachment(RootComponent);
	IdolBaseMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 0.0f));
	IdolBaseMesh->SetRelativeScale3D(FVector(2.8f, 2.8f, 2.8f));
	IdolBaseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (LanternFinder.Succeeded())
	{
		IdolBaseMesh->SetStaticMesh(LanternFinder.Object);
	}

	IdolPillarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("IdolPillarMesh"));
	IdolPillarMesh->SetupAttachment(RootComponent);
	IdolPillarMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 74.0f));
	IdolPillarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	IdolPillarMesh->SetHiddenInGame(true);
	IdolPillarMesh->SetVisibility(false);

	IdolFlameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("IdolFlameMesh"));
	IdolFlameMesh->SetupAttachment(RootComponent);
	IdolFlameMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 66.0f));
	IdolFlameMesh->SetRelativeScale3D(FVector(0.14f, 0.14f, 0.22f));
	IdolFlameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	IdolFlameMesh->SetCastShadow(false);
	if (SphereFinder.Succeeded())
	{
		IdolFlameMesh->SetStaticMesh(SphereFinder.Object);
	}
	if (EmberMatFinder.Succeeded())
	{
		IdolFlameMesh->SetMaterial(0, EmberMatFinder.Object);
	}

	EmberLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("EmberLight"));
	EmberLight->SetupAttachment(RootComponent);
	EmberLight->SetRelativeLocation(FVector(0.0f, 0.0f, 66.0f));
	EmberLight->SetLightColor(FLinearColor(0.32f, 0.44f, 0.62f, 1.0f));
	EmberLight->SetIntensityUnits(ELightUnits::Unitless);
	EmberLight->bUseInverseSquaredFalloff = false;
	EmberLight->LightFalloffExponent = 2.6f;
	EmberLight->SetIntensity(0.25f);
	EmberLight->SetAttenuationRadius(520.0f);
	EmberLight->SetSourceRadius(36.0f);
	EmberLight->SetSoftSourceRadius(56.0f);
	EmberLight->SetSpecularScale(0.24f);
	EmberLight->SetCastShadows(false);

	EmberParticles = CreateDefaultSubobject<UNiagaraComponent>(TEXT("EmberParticles"));
	EmberParticles->SetupAttachment(RootComponent);
	EmberParticles->SetRelativeLocation(FVector(0.0f, 0.0f, 58.0f));
	EmberParticles->bAutoActivate = false;
	if (EmberVFXFinder.Succeeded())
	{
		EmberVFXAsset = EmberVFXFinder.Object;
		EmberParticles->SetAsset(EmberVFXFinder.Object);
	}
}

namespace
{
	TMap<TWeakObjectPtr<UWorld>, TWeakObjectPtr<ASculptorsIdol>> GWorldLightOwners;
}

void ASculptorsIdol::BeginPlay()
{
	Super::BeginPlay();
	if (IdolFlameMesh)
	{
		BaseFlameScale = IdolFlameMesh->GetRelativeScale3D();
	}
	if (IdolBaseMesh && IdolBaseMesh->GetStaticMesh())
	{
		const FBox Bounds = IdolBaseMesh->GetStaticMesh()->GetBoundingBox();
		const FVector S = IdolBaseMesh->GetRelativeScale3D();
		if (Bounds.IsValid)
		{
			const float ScaledMinZ = FMath::Min(Bounds.Min.Z * S.Z, Bounds.Max.Z * S.Z);
			const float ScaledMaxZ = FMath::Max(Bounds.Min.Z * S.Z, Bounds.Max.Z * S.Z);
			LanternHeight = FMath::Max(10.0f, ScaledMaxZ - ScaledMinZ);
			IdolBaseMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -ScaledMinZ));
			BaseFlameLocation = FVector(0.0f, 0.0f, LanternHeight * 0.38f);
			if (IdolFlameMesh)
			{
				IdolFlameMesh->SetRelativeLocation(BaseFlameLocation);
			}
			if (EmberLight)
			{
				EmberLight->SetRelativeLocation(BaseFlameLocation + FVector(0.0f, 0.0f, 8.0f));
			}
			if (EmberParticles)
			{
				EmberParticles->SetRelativeLocation(BaseFlameLocation);
			}
		}
	}
	if (TriggerSphere)
	{
		TriggerSphere->SetSphereRadius(InteractionRadius);
	}
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		Reg->RegisterIdol(this);
	}

	// Apply immediate baseline state (discovered if bStartsDiscovered or no GraceId, e.g. Arena Idol).
	// Defer the save-backed HasDiscoveredGrace check by 1 tick so LoadPlayerSave() finishes first.
	bIsDiscovered = bStartsDiscovered || GraceId.IsNone();
	ApplyDiscoveryVisuals(bIsDiscovered);

	CachedFlickerLights.Empty();
	for (auto It = GWorldLightOwners.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !It.Value().IsValid() || It.Value()->IsActorBeingDestroyed())
		{
			It.RemoveCurrent();
		}
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimerForNextTick(this, &ASculptorsIdol::RefreshDiscoveryState);

		TWeakObjectPtr<ASculptorsIdol>& WorldOwner = GWorldLightOwners.FindOrAdd(World);
		ASculptorsIdol* ExistingOwner = WorldOwner.Get();
		if (!ExistingOwner || ExistingOwner->IsActorBeingDestroyed())
		{
			WorldOwner = this;
			TArray<AActor*> Lights;
			UGameplayStatics::GetAllActorsOfClass(World, APointLight::StaticClass(), Lights);
			int32 Idx = 0;
			for (AActor* A : Lights)
			{
				if (const APointLight* PL = Cast<APointLight>(A))
				{
					if (UPointLightComponent* PLC = Cast<UPointLightComponent>(PL->GetLightComponent()))
					{
						// Only flicker genuinely warm torch/lantern/forge lights (skip neutral white and cool moonlight fill)
						const FLinearColor Color = PLC->GetLightColor();
						if (Color.R > Color.B + 0.06f)
						{
							CachedFlickerLights.Add({PLC, PLC->Intensity, Idx * 1.73f, 3.6f + (Idx % 5) * 0.55f});
							++Idx;
						}
					}
				}
			}
		}
	}
}

void ASculptorsIdol::RefreshDiscoveryState()
{
	if (bStartsDiscovered && !GraceId.IsNone())
	{
		UWorld* World = GetWorld();
		AAshboundPlayerController* PC = World ? Cast<AAshboundPlayerController>(World->GetFirstPlayerController()) : nullptr;
		if (!PC)
		{
			if (World)
			{
				World->GetTimerManager().SetTimerForNextTick(this, &ASculptorsIdol::RefreshDiscoveryState);
			}
			return;
		}
		if (!PC->HasDiscoveredGrace(GraceId))
		{
			const FText BannerName = GraceDisplayName.IsEmpty()
				? FText::FromString(TEXT("Site of Grace"))
				: GraceDisplayName;
			PC->DiscoverGrace(GraceId, BannerName);
		}
	}
	if (bIsDiscovered)
	{
		return;
	}
	bool bShouldBeDiscovered = bStartsDiscovered || GraceId.IsNone();
	if (!bShouldBeDiscovered && GetWorld())
	{
		if (const AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetWorld()->GetFirstPlayerController()))
		{
			bShouldBeDiscovered = PC->HasDiscoveredGrace(GraceId);
		}
	}
	bIsDiscovered = bShouldBeDiscovered;
	ApplyDiscoveryVisuals(bIsDiscovered);
}

void ASculptorsIdol::ApplyDiscoveryVisuals(bool bDiscovered)
{
	if (IdolFlameMesh)
	{
		IdolFlameMesh->SetHiddenInGame(!bDiscovered);
		IdolFlameMesh->SetVisibility(bDiscovered);
		if (bDiscovered && IgnitionTimer <= 0.0f)
		{
			IdolFlameMesh->SetRelativeLocation(BaseFlameLocation);
			IdolFlameMesh->SetRelativeScale3D(BaseFlameScale);
		}
	}
	if (EmberLight)
	{
		if (bDiscovered)
		{
			EmberLight->SetLightColor(FLinearColor(1.0f, 0.62f, 0.24f, 1.0f));
			EmberLight->SetIntensity(IgnitionTimer > 0.0f ? 11.5f : 2.6f);
			EmberLight->SetAttenuationRadius(580.0f);
		}
		else
		{
			EmberLight->SetLightColor(FLinearColor(0.32f, 0.44f, 0.62f, 1.0f));
			EmberLight->SetIntensity(0.25f);
			EmberLight->SetAttenuationRadius(280.0f);
		}
	}
	if (EmberParticles)
	{
		if (bDiscovered)
		{
			if (EmberVFXAsset && !EmberParticles->GetAsset())
			{
				EmberParticles->SetAsset(EmberVFXAsset);
			}
			EmberParticles->Activate(true);
		}
		else
		{
			EmberParticles->DeactivateImmediate();
		}
	}
}

void ASculptorsIdol::IgniteGrace(AAshboundCharacter* InteractingPlayer)
{
	if (bIsDiscovered)
	{
		return;
	}
	bIsDiscovered = true;
	IgnitionTimer = IgnitionDuration;

	if (IdolFlameMesh)
	{
		IdolFlameMesh->SetHiddenInGame(false);
		IdolFlameMesh->SetVisibility(true);
		IdolFlameMesh->SetRelativeLocation(BaseFlameLocation);
		IdolFlameMesh->SetRelativeScale3D(BaseFlameScale * 0.08f);
	}
	ApplyDiscoveryVisuals(true);

	UWorld* World = GetWorld();
	if (World && EmberVFXAsset)
	{
		const FVector FlameWorldLocation = IdolFlameMesh
			? IdolFlameMesh->GetComponentLocation()
			: GetActorTransform().TransformPosition(BaseFlameLocation);
		const FRotator FlameWorldRotation = IdolFlameMesh
			? IdolFlameMesh->GetComponentRotation()
			: GetActorRotation();
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			EmberVFXAsset,
			FlameWorldLocation,
			FlameWorldRotation,
			FVector(1.45f),
			true,
			true);
	}

	const FText BannerName = GraceDisplayName.IsEmpty()
		? FText::FromString(TEXT("SITE OF GRACE"))
		: GraceDisplayName;

	AAshboundPlayerController* PC = InteractingPlayer
		? Cast<AAshboundPlayerController>(InteractingPlayer->GetController())
		: (World ? Cast<AAshboundPlayerController>(World->GetFirstPlayerController()) : nullptr);

	if (PC)
	{
		PC->DiscoverGrace(GraceId, BannerName);
		PC->ShowWorldNotice(FText::FromString(TEXT("GRACE DISCOVERED")), BannerName);
	}

	if (World && InteractingPlayer)
	{
		if (const UCombatStateComponent* State = InteractingPlayer->GetCombatStateComponent())
		{
			if (State->FeedbackData && State->FeedbackData->LevelUpSFX)
			{
				UGameplayStatics::PlaySound2D(
					World,
					State->FeedbackData->LevelUpSFX,
					0.88f * State->SFXVolumeScale,
					1.04f);
			}
		}
	}
}

void ASculptorsIdol::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}
	// Restore original point-light intensities and release world flicker ownership cleanly.
	for (const FFlickerLightEntry& E : CachedFlickerLights)
	{
		if (UPointLightComponent* PLC = E.Light.Get())
		{
			PLC->SetIntensity(E.BaseIntensity);
		}
	}
	if (UWorld* World = GetWorld())
	{
		if (TWeakObjectPtr<ASculptorsIdol>* Found = GWorldLightOwners.Find(World); Found && Found->Get() == this)
		{
			GWorldLightOwners.Remove(World);
		}
	}
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		Reg->UnregisterIdol(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ASculptorsIdol::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FlickerClock += DeltaSeconds;

	for (const FFlickerLightEntry& E : CachedFlickerLights)
	{
		if (UPointLightComponent* PLC = E.Light.Get())
		{
			const float W1 = FMath::Sin(FlickerClock * E.Speed + E.Phase);
			const float W2 = FMath::Sin(FlickerClock * (E.Speed * 2.31f) + E.Phase * 1.9f);
			const float Pulse = 1.0f + 0.14f * W1 + 0.06f * W2;
			PLC->SetIntensity(E.BaseIntensity * Pulse);
		}
	}

	if (!bIsDiscovered)
	{
		if (EmberLight)
		{
			const float ColdPulse = 0.25f + 0.03f * FMath::Sin(FlickerClock * 1.4f);
			EmberLight->SetIntensity(ColdPulse);
		}
		return;
	}

	if (IgnitionTimer > 0.0f)
	{
		IgnitionTimer = FMath::Max(0.0f, IgnitionTimer - DeltaSeconds);
		const float Alpha = 1.0f - (IgnitionTimer / IgnitionDuration);

		// Fast flare peak followed by smooth settle into warm alive lantern glow.
		const float FlareCurve = (Alpha < 0.22f)
			? FMath::InterpEaseOut(0.3f, 1.0f, Alpha / 0.22f, 2.0f)
			: FMath::InterpEaseInOut(1.0f, 0.0f, (Alpha - 0.22f) / 0.78f, 2.2f);

		if (EmberLight)
		{
			const float Intensity = 2.6f + 10.5f * FlareCurve;
			EmberLight->SetIntensity(Intensity);
			EmberLight->SetLightColor(FLinearColor::LerpUsingHSV(
				FLinearColor(1.0f, 0.62f, 0.24f, 1.0f),
				FLinearColor(1.0f, 0.86f, 0.45f, 1.0f),
				FlareCurve));
			EmberLight->SetAttenuationRadius(580.0f + 420.0f * FlareCurve);
		}
		if (IdolFlameMesh)
		{
			float FlameScaleMult = 1.0f;
			if (Alpha < 0.30f)
			{
				FlameScaleMult = FMath::Lerp(0.08f, 1.32f, FMath::InterpEaseOut(0.0f, 1.0f, Alpha / 0.30f, 2.0f));
			}
			else
			{
				FlameScaleMult = FMath::Lerp(1.32f, 1.0f, FMath::InterpEaseInOut(0.0f, 1.0f, (Alpha - 0.30f) / 0.70f, 2.0f));
			}
			const float Lift = FMath::Sin(Alpha * UE_PI) * 5.5f;
			IdolFlameMesh->SetRelativeLocation(BaseFlameLocation + FVector(0.0f, 0.0f, Lift));
			IdolFlameMesh->SetRelativeScale3D(BaseFlameScale * FlameScaleMult);
		}
		return;
	}

	// Alive discovered idle breathing glow + gentle flame bob/flicker inside the lantern cage.
	const float W1 = FMath::Sin(FlickerClock * 4.8f + 0.37f);
	const float W2 = FMath::Sin(FlickerClock * 11.1f + 1.15f);
	const float Breathe = FMath::Sin(FlickerClock * 1.9f);
	if (EmberLight)
	{
		const float Pulse = 1.0f + 0.16f * W1 + 0.07f * W2 + 0.06f * Breathe;
		EmberLight->SetIntensity(2.6f * Pulse);
		EmberLight->SetAttenuationRadius(580.0f + 32.0f * Breathe);
		const float WarmShift = 0.58f + 0.06f * W1;
		EmberLight->SetLightColor(FLinearColor(1.0f, WarmShift, 0.22f, 1.0f));
	}
	if (IdolFlameMesh)
	{
		const float BobZ = 2.4f * FMath::Sin(FlickerClock * 2.6f) + 0.7f * W2;
		const float ScaleXY = 1.0f + 0.09f * W1 + 0.04f * W2;
		const float ScaleZ = 1.0f + 0.14f * W1 + 0.05f * Breathe;
		IdolFlameMesh->SetRelativeLocation(BaseFlameLocation + FVector(0.0f, 0.0f, BobZ));
		IdolFlameMesh->SetRelativeScale3D(FVector(
			BaseFlameScale.X * ScaleXY,
			BaseFlameScale.Y * ScaleXY,
			BaseFlameScale.Z * ScaleZ));
	}
}

void ASculptorsIdol::RestAtIdol(AAshboundCharacter* PlayerChar)
{
	if (PlayerChar)
	{
		if (UPostureComponent* PostureComp = PlayerChar->GetPostureComponent())
		{
			PostureComp->RestoreAll();
		}
		if (UCombatStateComponent* StateComp = PlayerChar->GetCombatStateComponent())
		{
			StateComp->ResetToIdle();
		}
		if (UProstheticComponent* Prosthetic = PlayerChar->FindComponentByClass<UProstheticComponent>())
		{
			Prosthetic->RestoreEmblems();
		}
	}

	if (!GetWorld())
	{
		return;
	}

	TArray<AActor*> Resettables;
	UGameplayStatics::GetAllActorsWithInterface(GetWorld(), UResettableCombatActor::StaticClass(), Resettables);
	for (AActor* Actor : Resettables)
	{
		if (Actor && Actor != PlayerChar)
		{
			IResettableCombatActor::Execute_ResetCombatActor(Actor);
		}
	}
	if (PlayerChar)
	{
		if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(PlayerChar->GetController()))
		{
			PC->RegisterRestedCheckpoint(PlayerChar->GetActorTransform());
		}
	}
}
