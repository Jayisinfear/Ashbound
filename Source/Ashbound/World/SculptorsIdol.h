#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SculptorsIdol.generated.h"

class USphereComponent;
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

private:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USphereComponent> TriggerSphere;
};
