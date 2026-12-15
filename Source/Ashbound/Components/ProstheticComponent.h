#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/AshboundCombatTypes.h"
#include "ProstheticComponent.generated.h"

class AActor;

/**
 * Phase 6 Stretch Component: Spirit Emblems + Loaded Shuriken, Firecracker, and Flame Vent.
 */
UCLASS(ClassGroup = (Ashbound), meta = (BlueprintSpawnableComponent))
class ASHBOUND_API UProstheticComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UProstheticComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prosthetic")
	int32 MaxSpiritEmblems = 15;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prosthetic")
	EProstheticType ActiveProsthetic = EProstheticType::LoadedShuriken;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prosthetic")
	float ShurikenRange = 1400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prosthetic")
	float FirecrackerRadius = 320.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prosthetic")
	float FlameVentRadius = 280.0f;

	UFUNCTION(BlueprintPure, Category = "Prosthetic")
	int32 GetRemainingEmblems() const { return RemainingEmblems; }

	UFUNCTION(BlueprintCallable, Category = "Prosthetic")
	void RestoreEmblems() { RemainingEmblems = MaxSpiritEmblems; }

	UFUNCTION(BlueprintCallable, Category = "Prosthetic")
	void CycleProsthetic();

	UFUNCTION(BlueprintCallable, Category = "Prosthetic")
	bool TryUseActiveProsthetic(AActor* TargetActor);

private:
	int32 RemainingEmblems = 15;

	bool ExecuteShuriken(AActor* TargetActor);
	bool ExecuteFirecracker();
	bool ExecuteFlameVent();
};
