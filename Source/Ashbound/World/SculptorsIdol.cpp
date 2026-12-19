#include "World/SculptorsIdol.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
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
	PrimaryActorTick.bCanEverTick = false;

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
