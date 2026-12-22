#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshboundExplorationReward.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;

/** One-time optional cache placed on the side route. */
UCLASS()
class ASHBOUND_API AAshboundExplorationReward : public AActor
{
	GENERATED_BODY()

public:
	AAshboundExplorationReward();
	virtual void BeginPlay() override;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Reward")
	FName RewardId = TEXT("DefaultEmberMemory");

protected:
	UPROPERTY(VisibleAnywhere, Category = "Reward")
	TObjectPtr<USphereComponent> CollectionTrigger;

	UPROPERTY(VisibleAnywhere, Category = "Reward")
	TObjectPtr<UStaticMeshComponent> RelicMesh;

	UPROPERTY(VisibleAnywhere, Category = "Reward")
	TObjectPtr<UPointLightComponent> EmberLight;

private:
	void CheckClaimedState();

	UFUNCTION()
	void HandleCollectionOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
