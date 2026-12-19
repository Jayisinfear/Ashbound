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

	UPROPERTY(BlueprintReadOnly, Category = "Animation|FootIK")
	bool bEnableFootIK = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|FootIK")
	float LeftFootEffectorZ = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|FootIK")
	float RightFootEffectorZ = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|FootIK")
	float PelvisOffsetZ = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|FootIK")
	FRotator LeftFootRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|FootIK")
	FRotator RightFootRot = FRotator::ZeroRotator;

private:
	void CacheOwnerReferences();
	float BaseMeshRelZ = -96.0f;
	bool bCapturedBaseMeshZ = false;
	bool bIsBossOwner = false;
	UPROPERTY(Transient)
	TObjectPtr<ACharacter> CachedCharacter;

	UPROPERTY(Transient)
	TObjectPtr<UCharacterMovementComponent> CachedMovement;

	UPROPERTY(Transient)
	TObjectPtr<UCombatStateComponent> CachedCombatState;

	UPROPERTY(Transient)
	TObjectPtr<UPostureComponent> CachedPosture;
};
