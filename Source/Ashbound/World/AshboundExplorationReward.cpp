#include "World/AshboundExplorationReward.h"
#include "AshboundCharacter.h"
#include "AshboundPlayerController.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AAshboundExplorationReward::AAshboundExplorationReward()
{
	PrimaryActorTick.bCanEverTick = false;

	CollectionTrigger = CreateDefaultSubobject<USphereComponent>(TEXT("CollectionTrigger"));
	SetRootComponent(CollectionTrigger);
	CollectionTrigger->InitSphereRadius(170.0f);
	CollectionTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollectionTrigger->SetCollisionObjectType(ECC_WorldDynamic);
	CollectionTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	CollectionTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	CollectionTrigger->SetGenerateOverlapEvents(true);

	RelicMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RelicMesh"));
	RelicMesh->SetupAttachment(CollectionTrigger);
	RelicMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -42.0f));
	RelicMesh->SetRelativeScale3D(FVector(0.26f));
	RelicMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RelicMesh->SetGenerateOverlapEvents(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RelicAsset(
		TEXT("/Game/Ashbound/Meshes/Blender/SM_ToroLantern.SM_ToroLantern"));
	if (RelicAsset.Succeeded())
	{
		RelicMesh->SetStaticMesh(RelicAsset.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RelicMat(
		TEXT("/Game/Ashbound/Materials/M_IdolEmber.M_IdolEmber"));
	if (RelicMat.Succeeded())
	{
		RelicMesh->SetMaterial(0, RelicMat.Object);
	}

	EmberLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("EmberLight"));
	EmberLight->SetupAttachment(CollectionTrigger);
	EmberLight->SetRelativeLocation(FVector(0.0f, 0.0f, 28.0f));
	EmberLight->SetIntensity(1050.0f);
	EmberLight->SetAttenuationRadius(420.0f);
	EmberLight->SetLightColor(FLinearColor(1.0f, 0.39f, 0.10f));
	EmberLight->SetCastShadows(false);
}

void AAshboundExplorationReward::BeginPlay()
{
	Super::BeginPlay();
	if (CollectionTrigger)
	{
		CollectionTrigger->OnComponentBeginOverlap.AddUniqueDynamic(this, &AAshboundExplorationReward::HandleCollectionOverlap);
	}
	// Defer save-state check by 1 tick (matching AshboundWorldEncounter) so controller save-load always finishes first.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimerForNextTick(this, &AAshboundExplorationReward::CheckClaimedState);
	}
}

void AAshboundExplorationReward::CheckClaimedState()
{
	if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr))
	{
		if (PC->HasClaimedExplorationReward(RewardId))
		{
			Destroy();
		}
	}
}

void AAshboundExplorationReward::HandleCollectionOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	AAshboundCharacter* Player = Cast<AAshboundCharacter>(OtherActor);
	AAshboundPlayerController* PC = Player ? Cast<AAshboundPlayerController>(Player->GetController()) : nullptr;
	if (PC && PC->TryClaimExplorationMemory(Player, RewardId))
	{
		Destroy();
	}
}
