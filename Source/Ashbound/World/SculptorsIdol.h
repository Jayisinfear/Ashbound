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

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Idol")
	float InteractionRadius = 260.0f;

	UFUNCTION(BlueprintCallable, Category = "Idol")
	void RestAtIdol(AAshboundCharacter* PlayerChar);

	FORCEINLINE UStaticMeshComponent* GetIdolBaseMesh() const { return IdolBaseMesh; }
	FORCEINLINE UStaticMeshComponent* GetIdolPillarMesh() const { return IdolPillarMesh; }
	FORCEINLINE UStaticMeshComponent* GetIdolFlameMesh() const { return IdolFlameMesh; }

private:
	struct FFlickerLightEntry
	{
		TWeakObjectPtr<UPointLightComponent> Light;
		float BaseIntensity = 2.0f;
		float Phase = 0.0f;
		float Speed = 4.0f;
	};
	TArray<FFlickerLightEntry> CachedFlickerLights;
	float FlickerClock = 0.0f;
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
