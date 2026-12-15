#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GameplayTagContainer.h"
#include "AshboundAnimInstance.generated.h"

class UCombatStateComponent;
class UPostureComponent;
class UCharacterMovementComponent;

/**
 * C++ AnimInstance base class so the AnimBP stays minimal graph wiring.
 */
UCLASS()
class ASHBOUND_API UAshboundAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

protected:
	UPROPERTY(BlueprintReadOnly, Category = "Animation|Locomotion")
	float GroundSpeed = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Locomotion")
	float MovementDirection = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Locomotion")
	bool bIsAirborne = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Locomotion")
	bool bShouldMove = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Combat")
	bool bIsLockedOn = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Combat")
	bool bIsGuarding = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Combat")
	bool bIsPostureBroken = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Combat")
	bool bIsHealing = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Combat")
	bool bIsDead = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Combat")
	FGameplayTagContainer ActiveCombatTags;

private:
	UPROPERTY(Transient)
	TObjectPtr<ACharacter> CachedCharacter;

	UPROPERTY(Transient)
	TObjectPtr<UCharacterMovementComponent> CachedMovement;

	UPROPERTY(Transient)
	TObjectPtr<UCombatStateComponent> CachedCombatState;

	UPROPERTY(Transient)
	TObjectPtr<UPostureComponent> CachedPosture;
};
