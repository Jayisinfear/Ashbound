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
#include "Combat/PostureComponent.h"
#include "Combat/AshboundCombatInterfaces.h"
#include "Components/ProstheticComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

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
	EmberLight->SetRelativeLocation(FVector(0.0f, 0.0f, 145.0f));
	EmberLight->SetLightColor(FLinearColor(1.0f, 0.56f, 0.22f, 1.0f));
	EmberLight->SetIntensityUnits(ELightUnits::Unitless);
	EmberLight->bUseInverseSquaredFalloff = false;
	EmberLight->LightFalloffExponent = 2.6f;
	EmberLight->SetIntensity(2.2f);
	EmberLight->SetAttenuationRadius(520.0f);
	EmberLight->SetSourceRadius(42.0f);
	EmberLight->SetSoftSourceRadius(64.0f);
	EmberLight->SetSpecularScale(0.24f);
	EmberLight->SetCastShadows(false);
}

namespace
{
	TMap<TWeakObjectPtr<UWorld>, TWeakObjectPtr<ASculptorsIdol>> GWorldLightOwners;
}

void ASculptorsIdol::BeginPlay()
{
	Super::BeginPlay();
	if (IdolBaseMesh && IdolBaseMesh->GetStaticMesh())
	{
		const FBox Bounds = IdolBaseMesh->GetStaticMesh()->GetBoundingBox();
		const FVector S = IdolBaseMesh->GetRelativeScale3D();
		if (Bounds.IsValid)
		{
			IdolBaseMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -Bounds.Min.Z * S.Z));
			if (IdolFlameMesh)
			{
				IdolFlameMesh->SetRelativeLocation(FVector(0.0f, 0.0f, (Bounds.Max.Z - Bounds.Min.Z) * S.Z * 0.62f));
			}
		}
	}
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		Reg->RegisterIdol(this);
	}
	CachedFlickerLights.Empty();
	if (EmberLight)
	{
		CachedFlickerLights.Add({EmberLight, EmberLight->Intensity, 0.37f, 5.2f});
	}
	for (auto It = GWorldLightOwners.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !It.Value().IsValid() || It.Value()->IsActorBeingDestroyed())
		{
			It.RemoveCurrent();
		}
	}
	if (UWorld* World = GetWorld())
	{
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

void ASculptorsIdol::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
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
}

void ASculptorsIdol::RestAtIdol(AAshboundCharacter* PlayerChar)
{
	if (PlayerChar)
	{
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
