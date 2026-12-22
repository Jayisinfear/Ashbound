#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshboundWorldScenery.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;

/** Groups repeated world scenery into instanced components. */
UCLASS()
class ASHBOUND_API AAshboundWorldScenery : public AActor
{
	GENERATED_BODY()
public:
	AAshboundWorldScenery();
	virtual void BeginPlay() override;
	UFUNCTION(BlueprintCallable, Category="World|Scenery")
	void AddCluster(UStaticMesh* Mesh, UMaterialInterface* Material, const TArray<FTransform>& Transforms, bool bCollision, bool bCastShadow = true);
private:
	void EnsureCourtNavigation();
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> SceneRoot;
	UPROPERTY(VisibleAnywhere, Instanced)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Clusters;
};
