#include "World/AshboundExploration.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

AAshboundMapPin::AAshboundMapPin()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	Beacon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beacon"));
	SetRootComponent(Beacon);
	Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beacon->SetCanEverAffectNavigation(false);
	Beacon->SetCastShadow(false);
	Beacon->bReceivesDecals = false;
	Beacon->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	// Thin warm golden Grace-ray instead of a chunky purple plastic rod.
	Beacon->SetRelativeScale3D(FVector(0.038f, 0.038f, 7.5f));
	UMaterialInterface* EmberMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ashbound/Materials/M_IdolEmber.M_IdolEmber"));
	if (!EmberMat)
	{
		EmberMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ashbound/Materials/M_LanternGlow.M_LanternGlow"));
	}
	if (EmberMat)
	{
		Beacon->SetMaterial(0, EmberMat);
	}

	BeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BeaconLight"));
	BeaconLight->SetupAttachment(Beacon);
	BeaconLight->SetRelativeLocation(FVector(0.f, 0.f, -20.f));
	BeaconLight->SetCastShadows(false);
	BeaconLight->SetLightColor(FLinearColor(1.0f, 0.68f, 0.22f));
	BeaconLight->SetAttenuationRadius(380.f);
	BeaconLight->SetIntensity(480.f);
}

void AAshboundMapPin::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Phase += DeltaSeconds;
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Phase * 2.6f);
	Beacon->SetRelativeScale3D(FVector(0.032f + 0.010f * Pulse, 0.032f + 0.010f * Pulse, 7.5f + 0.45f * Pulse));
	if (BeaconLight)
	{
		BeaconLight->SetIntensity(360.f + 220.f * Pulse);
	}
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (PC && PC->GetPawn())
	{
		const FVector PawnLoc = PC->GetPawn()->GetActorLocation();
		const FVector PinLoc = GetActorLocation();
		if (FVector::Dist2D(PawnLoc, PinLoc) < 220.f && FMath::Abs(PawnLoc.Z - PinLoc.Z) < 600.f)
		{
			Destroy();
		}
	}
}

AAshboundMapLandmark::AAshboundMapLandmark()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	SetActorEnableCollision(false);
}

AAshboundWorldBoundary::AAshboundWorldBoundary()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	const FVector Centers[] = {FVector(118500,0,6000), FVector(-118500,0,6000),
		FVector(0,118500,6000), FVector(0,-118500,6000)};
	for (int32 I = 0; I < 4; ++I)
	{
		UBoxComponent* Wall = CreateDefaultSubobject<UBoxComponent>(*FString::Printf(TEXT("Boundary%d"), I));
		Wall->SetupAttachment(RootComponent);
		Wall->SetRelativeLocation(Centers[I]);
		Wall->SetBoxExtent(I < 2 ? FVector(100,118600,30000) : FVector(118600,100,30000));
		Wall->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
		Wall->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Wall->SetCanEverAffectNavigation(false);
		Walls.Add(Wall);
	}
}

AAshboundWildlife::AAshboundWildlife()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
	Body->SetCastShadow(false);
	Body->bReceivesDecals = false;
	Body->SetCullDistance(18000.f);
}

void AAshboundWildlife::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorLocation();
	GroundZ = Home.Z;
	Clock = FMath::Fmod(FMath::Abs(Home.X * 0.013f + Home.Y * 0.017f), 100.f);

	// Retire boxy static-mesh grazers completely (no asset loading, no 20Hz SetStaticMesh thrashing).
	if (!bMoth)
	{
		Body->SetStaticMesh(nullptr);
		Body->SetVisibility(false, true);
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
		SetActorTickEnabled(false);
		return;
	}

	// Present ambient moths as subtle, tiny warm-ember firefly/ash wisps.
	UStaticMesh* WispMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Body->SetStaticMesh(WispMesh);
	UMaterialInterface* EmberMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ashbound/Materials/M_IdolEmber.M_IdolEmber"));
	if (!EmberMat)
	{
		EmberMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ashbound/Materials/M_LanternGlow.M_LanternGlow"));
	}
	if (EmberMat)
	{
		Body->SetMaterial(0, EmberMat);
	}
	Body->SetCastShadow(false);
	Body->bReceivesDecals = false;
	Body->SetWorldScale3D(FVector(0.065f));
}

void AAshboundWildlife::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bMoth) { return; }

	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const bool bNearby = PC && PC->GetPawn() && FVector::DistSquared2D(PC->GetPawn()->GetActorLocation(), Home) < FMath::Square(18000.f);
	const float Interval = bNearby ? 0.05f : 0.75f;
	if (!FMath::IsNearlyEqual(GetActorTickInterval(), Interval)) { SetActorTickInterval(Interval); }
	if (!bNearby) { return; }

	Clock += DeltaSeconds;
	const float DriftRadius = FMath::Min(RoamRadius * 0.45f, 320.f);
	const float T = Clock * 0.34f;
	FVector P = Home + FVector(
		FMath::Sin(T) * DriftRadius + FMath::Sin(T * 2.1f) * 28.f,
		FMath::Cos(T * 0.77f) * DriftRadius * 0.65f + FMath::Cos(T * 1.9f) * 24.f,
		0.f);

	ProbeTimer -= DeltaSeconds;
	if (ProbeTimer <= 0.f && GetWorld())
	{
		ProbeTimer = 0.75f;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(WildlifeGround), false, this);
		if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0,0,2500), P - FVector(0,0,5000), ECC_Visibility, Params))
		{
			GroundZ = Hit.ImpactPoint.Z;
		}
	}

	// Soft drifting ember height & gentle organic flicker (no giant bouncing blobs).
	P.Z = GroundZ + 92.f + 12.f * FMath::Sin(Clock * 1.35f) + 5.f * FMath::Cos(Clock * 2.7f);
	const float Flicker = 0.5f + 0.5f * FMath::Sin(Clock * 3.8f + Home.X * 0.02f);
	const float WispScale = FMath::Lerp(0.05f, 0.085f, Flicker);
	Body->SetWorldScale3D(FVector(WispScale));
	SetActorLocation(P);
}
