#include "World/AshboundExplorationReward.h"
#include "AshboundCharacter.h"
#include "AshboundPlayerController.h"
#include "CollisionQueryParams.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AAshboundExplorationReward::AAshboundExplorationReward()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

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
		DefaultLanternMesh = RelicAsset.Object;
		RelicMesh->SetStaticMesh(DefaultLanternMesh);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RelicMat(
		TEXT("/Game/Ashbound/Materials/M_IdolEmber.M_IdolEmber"));
	if (RelicMat.Succeeded())
	{
		DefaultLanternMaterial = RelicMat.Object;
		RelicMesh->SetMaterial(0, DefaultLanternMaterial);
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ChestAsset(
		TEXT("/Game/Megascans/3D_Assets/OldWoodenChest/SM_OldWoodenChest.SM_OldWoodenChest"));
	if (ChestAsset.Succeeded())
	{
		ChestMesh = ChestAsset.Object;
	}

	BeaconMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeaconMesh"));
	BeaconMesh->SetupAttachment(CollectionTrigger);
	BeaconMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 65.0f));
	BeaconMesh->SetRelativeRotation(FRotator(45.0f, 0.0f, 45.0f));
	BeaconMesh->SetRelativeScale3D(FVector(0.085f, 0.085f, 0.14f));
	BeaconMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BeaconMesh->SetGenerateOverlapEvents(false);
	BeaconMesh->SetCastShadow(false);
	BeaconMesh->SetVisibility(false);
	BeaconMesh->SetHiddenInGame(true);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BeaconAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (BeaconAsset.Succeeded())
	{
		BeaconMesh->SetStaticMesh(BeaconAsset.Object);
	}
	if (DefaultLanternMaterial)
	{
		BeaconMesh->SetMaterial(0, DefaultLanternMaterial);
	}

	EmberLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("EmberLight"));
	EmberLight->SetupAttachment(CollectionTrigger);
	EmberLight->SetRelativeLocation(FVector(0.0f, 0.0f, 28.0f));
	EmberLight->SetIntensity(1050.0f);
	EmberLight->SetAttenuationRadius(420.0f);
	EmberLight->SetLightColor(FLinearColor(1.0f, 0.39f, 0.10f));
	EmberLight->SetCastShadows(false);
}

void AAshboundExplorationReward::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyVisualStyle();
}

void AAshboundExplorationReward::BeginPlay()
{
	Super::BeginPlay();
	ApplyVisualStyle();
	SetActorTickEnabled(bIsTreasureChest);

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

void AAshboundExplorationReward::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bIsTreasureChest || !BeaconMesh || !BeaconMesh->IsVisible())
	{
		return;
	}
	FloatClock += DeltaSeconds;
	const float BobOffset = FMath::Sin(FloatClock * 2.6f) * 9.0f;
	BeaconMesh->SetRelativeLocation(FVector(0.0f, 0.0f, BeaconBaseZ + BobOffset));
	BeaconMesh->SetRelativeRotation(FRotator(45.0f, FloatClock * 52.0f, 45.0f));
}

void AAshboundExplorationReward::ApplyVisualStyle()
{
	GroundLocalZ = -42.0f;
	if (UWorld* World = GetWorld())
	{
		const FVector Loc = GetActorLocation();
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(AshboundRewardGround), false, this);
		if (World->LineTraceSingleByChannel(Hit, Loc + FVector(0.0f, 0.0f, 60.0f), Loc - FVector(0.0f, 0.0f, 480.0f), ECC_WorldStatic, Params))
		{
			GroundLocalZ = GetActorTransform().InverseTransformPosition(Hit.ImpactPoint).Z;
		}
	}

	if (bIsTreasureChest && !ChestMesh)
	{
		ChestMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Megascans/3D_Assets/OldWoodenChest/SM_OldWoodenChest.SM_OldWoodenChest"));
	}
	if (!DefaultLanternMesh)
	{
		DefaultLanternMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/Blender/SM_ToroLantern.SM_ToroLantern"));
	}
	if (!DefaultLanternMaterial)
	{
		DefaultLanternMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ashbound/Materials/M_IdolEmber.M_IdolEmber"));
	}

	if (!RelicMesh)
	{
		return;
	}

	if (bIsTreasureChest && ChestMesh)
	{
		RelicMesh->SetStaticMesh(ChestMesh);
		RelicMesh->SetMaterial(0, nullptr); // Use native Megascans PBR chest material.

		const FBox Box = ChestMesh->GetBoundingBox();
		const FVector Size = Box.IsValid ? Box.GetSize() : FVector(90.0f, 60.0f, 65.0f);
		const float MaxHoriz = FMath::Max(Size.X, Size.Y);
		const float Scale = (MaxHoriz > 1.0f && (MaxHoriz < 45.0f || MaxHoriz > 220.0f))
			? FMath::Clamp(105.0f / MaxHoriz, 0.25f, 3.0f)
			: 1.15f;
		const float MinZ = Box.IsValid ? Box.Min.Z * Scale : 0.0f;
		const float MaxZ = Box.IsValid ? Box.Max.Z * Scale : 70.0f;
		const float ChestHeight = FMath::Max(MaxZ - MinZ, 40.0f);

		RelicMesh->SetRelativeScale3D(FVector(Scale));
		RelicMesh->SetRelativeLocation(FVector(0.0f, 0.0f, GroundLocalZ - MinZ));
		RelicMesh->SetCastShadow(true);

		BeaconBaseZ = GroundLocalZ + ChestHeight + 62.0f;
		if (BeaconMesh)
		{
			if (DefaultLanternMaterial)
			{
				BeaconMesh->SetMaterial(0, DefaultLanternMaterial);
			}
			BeaconMesh->SetRelativeLocation(FVector(0.0f, 0.0f, BeaconBaseZ));
			BeaconMesh->SetVisibility(true);
			BeaconMesh->SetHiddenInGame(false);
		}
		if (EmberLight)
		{
			EmberLight->SetRelativeLocation(FVector(0.0f, 0.0f, GroundLocalZ + ChestHeight + 28.0f));
			EmberLight->SetLightColor(FLinearColor(1.0f, 0.78f, 0.28f));
			EmberLight->SetIntensity(1200.0f);
			EmberLight->SetAttenuationRadius(480.0f);
			EmberLight->SetSoftSourceRadius(22.0f);
			EmberLight->SetSpecularScale(0.35f);
		}
	}
	else
	{
		if (DefaultLanternMesh)
		{
			RelicMesh->SetStaticMesh(DefaultLanternMesh);
		}
		if (DefaultLanternMaterial)
		{
			RelicMesh->SetMaterial(0, DefaultLanternMaterial);
		}
		const float Scale = 0.26f;
		const FBox Box = RelicMesh->GetStaticMesh() ? RelicMesh->GetStaticMesh()->GetBoundingBox() : FBox(ForceInit);
		const float MinZ = Box.IsValid ? Box.Min.Z * Scale : 0.0f;
		RelicMesh->SetRelativeScale3D(FVector(Scale));
		RelicMesh->SetRelativeLocation(FVector(0.0f, 0.0f, GroundLocalZ - MinZ));
		RelicMesh->SetCastShadow(false);

		if (BeaconMesh)
		{
			BeaconMesh->SetVisibility(false);
			BeaconMesh->SetHiddenInGame(true);
		}
		if (EmberLight)
		{
			EmberLight->SetRelativeLocation(FVector(0.0f, 0.0f, GroundLocalZ + 70.0f));
			EmberLight->SetLightColor(FLinearColor(1.0f, 0.39f, 0.10f));
			EmberLight->SetIntensity(1050.0f);
			EmberLight->SetAttenuationRadius(420.0f);
		}
	}
}

void AAshboundExplorationReward::CheckClaimedState()
{
	if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr))
	{
		if (PC->HasClaimedExplorationReward(RewardId))
		{
			bClaimed = true;
			Destroy();
		}
	}
}

void AAshboundExplorationReward::HandleCollectionOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bClaimed)
	{
		return;
	}
	AAshboundCharacter* Player = Cast<AAshboundCharacter>(OtherActor);
	if (!Player || !Player->IsPlayerControlled())
	{
		return;
	}
	AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(Player->GetController());
	if (!PC)
	{
		return;
	}

	const FText FinalTitle = !RewardTitle.IsEmpty()
		? RewardTitle
		: FText::FromString(bIsTreasureChest ? TEXT("Treasure Found") : TEXT("Ember Memory"));

	FText FinalBody = RewardDescription;
	if (FinalBody.IsEmpty())
	{
		TArray<FString> Parts;
		if (AshReward > 0)
		{
			Parts.Add(FString::Printf(TEXT("+%d Ash"), AshReward));
		}
		if (BonusMaxGourds > 0)
		{
			Parts.Add(FString::Printf(TEXT("+%d Max Flask Charge%s"), BonusMaxGourds, BonusMaxGourds == 1 ? TEXT("") : TEXT("s")));
		}
		if (BonusMaxEmblems > 0)
		{
			Parts.Add(FString::Printf(TEXT("+%d Max Kunai"), BonusMaxEmblems));
		}
		if (bRefillConsumables)
		{
			Parts.Add(TEXT("Consumables Refilled"));
		}
		FinalBody = Parts.IsEmpty()
			? FText::FromString(TEXT("Recovered an echo of ash."))
			: FText::FromString(FString::Join(Parts, TEXT(" • ")));
	}

	if (PC->TryClaimLootReward(Player, RewardId, AshReward, BonusMaxGourds, BonusMaxEmblems, bRefillConsumables, FinalTitle, FinalBody))
	{
		bClaimed = true;
		Destroy();
	}
}
