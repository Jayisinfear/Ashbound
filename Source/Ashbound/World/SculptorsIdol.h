#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SculptorsIdol.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UNiagaraComponent;
class UNiagaraSystem;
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

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Idol")
	FName GraceId;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Idol")
	FText GraceDisplayName;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Idol")
	bool bStartsDiscovered = false;

	UFUNCTION(BlueprintPure, Category = "Idol")
	bool IsDiscovered() const { return bIsDiscovered; }

	UFUNCTION(BlueprintCallable, Category = "Idol")
	void IgniteGrace(AAshboundCharacter* InteractingPlayer);

	UFUNCTION(BlueprintCallable, Category = "Idol")
	void RestAtIdol(AAshboundCharacter* PlayerChar);

	FORCEINLINE UStaticMeshComponent* GetIdolBaseMesh() const { return IdolBaseMesh; }
	FORCEINLINE UStaticMeshComponent* GetIdolPillarMesh() const { return IdolPillarMesh; }
	FORCEINLINE UStaticMeshComponent* GetIdolFlameMesh() const { return IdolFlameMesh; }

private:
	void RefreshDiscoveryState();
	void ApplyDiscoveryVisuals(bool bDiscovered);

	struct FFlickerLightEntry
	{
		TWeakObjectPtr<UPointLightComponent> Light;
		float BaseIntensity = 2.0f;
		float Phase = 0.0f;
		float Speed = 4.0f;
	};
	TArray<FFlickerLightEntry> CachedFlickerLights;
	float FlickerClock = 0.0f;
	float IgnitionTimer = 0.0f;
	static constexpr float IgnitionDuration = 1.6f;
	bool bIsDiscovered = false;
	FVector BaseFlameLocation = FVector(0.0f, 0.0f, 66.0f);
	FVector BaseFlameScale = FVector(0.14f, 0.14f, 0.22f);
	float LanternHeight = 145.0f;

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

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UNiagaraComponent> EmberParticles;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> EmberVFXAsset;
};
