#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshboundExplorationReward.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;

/** One-time treasure chest or ember memory pickup placed across the world. */
UCLASS()
class ASHBOUND_API AAshboundExplorationReward : public AActor
{
	GENERATED_BODY()

public:
	AAshboundExplorationReward();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Reward")
	FName RewardId = TEXT("DefaultEmberMemory");

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Reward")
	int32 AshReward = 220;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Reward")
	int32 BonusMaxGourds = 0;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Reward")
	int32 BonusMaxEmblems = 0;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Reward")
	bool bRefillConsumables = false;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Reward")
	FText RewardTitle;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Reward")
	FText RewardDescription;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Reward")
	bool bIsTreasureChest = false;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Reward")
	TObjectPtr<USphereComponent> CollectionTrigger;

	UPROPERTY(VisibleAnywhere, Category = "Reward")
	TObjectPtr<UStaticMeshComponent> RelicMesh;

	UPROPERTY(VisibleAnywhere, Category = "Reward")
	TObjectPtr<UStaticMeshComponent> BeaconMesh;

	UPROPERTY(VisibleAnywhere, Category = "Reward")
	TObjectPtr<UPointLightComponent> EmberLight;

private:
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> DefaultLanternMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> DefaultLanternMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> ChestMesh;

	float GroundLocalZ = -42.0f;
	float BeaconBaseZ = 65.0f;
	float FloatClock = 0.0f;
	bool bClaimed = false;

	void ApplyVisualStyle();
	void CheckClaimedState();

	UFUNCTION()
	void HandleCollectionOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
