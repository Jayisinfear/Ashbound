#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SculptorsIdol.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class AAshboundCharacter;

/**
 * Checkpoint actor that restores the player and cleanly resets all IResettableCombatActor instances.
 */
UCLASS()
class ASHBOUND_API ASculptorsIdol : public AActor
{
	GENERATED_BODY()

public:
	ASculptorsIdol();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Idol")
	float InteractionRadius = 260.0f;

	UFUNCTION(BlueprintCallable, Category = "Idol")
	void RestAtIdol(AAshboundCharacter* PlayerChar);

	FORCEINLINE UStaticMeshComponent* GetIdolBaseMesh() const { return IdolBaseMesh; }
	FORCEINLINE UStaticMeshComponent* GetIdolPillarMesh() const { return IdolPillarMesh; }
	FORCEINLINE UStaticMeshComponent* GetIdolFlameMesh() const { return IdolFlameMesh; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USphereComponent> TriggerSphere;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> IdolBaseMesh;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> IdolPillarMesh;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> IdolFlameMesh;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> EmberLight;
};
