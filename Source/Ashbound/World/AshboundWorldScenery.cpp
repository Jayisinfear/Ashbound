#include "World/AshboundWorldScenery.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "NavigationSystem.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "EngineUtils.h"

AAshboundWorldScenery::AAshboundWorldScenery()
{
	PrimaryActorTick.bCanEverTick = false;
	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(SceneRoot);
	SceneRoot->SetMobility(EComponentMobility::Static);
}

void AAshboundWorldScenery::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->GetTimerManager().SetTimerForNextTick(this, &AAshboundWorldScenery::EnsureCourtNavigation);
}

void AAshboundWorldScenery::EnsureCourtNavigation()
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav) { return; }
	for (TActorIterator<ANavMeshBoundsVolume> It(GetWorld()); It; ++It)
	{
		FNavLocation Point;
		if (!Nav->ProjectPointToNavigation(It->GetActorLocation() - FVector(0, 0, 500), Point, FVector(500, 500, 700)))
		{
			Nav->Build();
			return;
		}
	}
}

void AAshboundWorldScenery::AddCluster(UStaticMesh* Mesh, UMaterialInterface* Material, const TArray<FTransform>& Transforms, bool bCollision, bool bCastShadow)
{
	if (!Mesh || Transforms.IsEmpty()) { return; }
	UHierarchicalInstancedStaticMeshComponent* Cluster = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
	Cluster->CreationMethod = EComponentCreationMethod::Instance;
	AddInstanceComponent(Cluster);
	Cluster->SetupAttachment(SceneRoot);
	Cluster->SetMobility(EComponentMobility::Static);
	Cluster->SetStaticMesh(Mesh);
	if (Material) { Cluster->SetMaterial(0, Material); }
	Cluster->SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
	Cluster->SetCanEverAffectNavigation(bCollision);
	Cluster->SetCastShadow(bCastShadow);
	Cluster->RegisterComponent();
	Cluster->AddInstances(Transforms, false, true);
	Clusters.Add(Cluster);
}
