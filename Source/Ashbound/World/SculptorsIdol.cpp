#include "World/SculptorsIdol.h"
#include "World/AshboundWorldSubsystem.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "UObject/ConstructorHelpers.h"
#include "AshboundCharacter.h"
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

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	IdolBaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("IdolBaseMesh"));
	IdolBaseMesh->SetupAttachment(RootComponent);
	IdolBaseMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 18.0f));
	IdolBaseMesh->SetRelativeScale3D(FVector(1.05f, 1.05f, 0.36f));
	IdolBaseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (CubeFinder.Succeeded())
	{
		IdolBaseMesh->SetStaticMesh(CubeFinder.Object);
	}

	IdolPillarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("IdolPillarMesh"));
	IdolPillarMesh->SetupAttachment(RootComponent);
	IdolPillarMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 74.0f));
	IdolPillarMesh->SetRelativeScale3D(FVector(0.46f, 0.46f, 0.85f));
	IdolPillarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (CylFinder.Succeeded())
	{
		IdolPillarMesh->SetStaticMesh(CylFinder.Object);
	}

	IdolFlameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("IdolFlameMesh"));
	IdolFlameMesh->SetupAttachment(RootComponent);
	IdolFlameMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 134.0f));
	IdolFlameMesh->SetRelativeScale3D(FVector(0.28f, 0.28f, 0.34f));
	IdolFlameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (SphereFinder.Succeeded())
	{
		IdolFlameMesh->SetStaticMesh(SphereFinder.Object);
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
}
