#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Combat/AshboundCombatInterfaces.h"
#include "AshboundEnemy.generated.h"

class UCombatStateComponent;
class UPostureComponent;
class UWeaponTraceComponent;
class UCombatAIComponent;
class UMotionWarpingComponent;

/**
 * Base Samurai enemy & Feel-Gauntlet training dummy implementing DangerReceiver & ResettableCombatActor.
 */
UCLASS()
class ASHBOUND_API AAshboundEnemy : public ACharacter, public IAshboundDangerReceiver, public IResettableCombatActor
{
	GENERATED_BODY()

public:
	AAshboundEnemy();

	virtual void BeginPlay() override;

	virtual void NotifyDanger_Implementation(const FVector& DangerLocation, AActor* DangerSource, EPerilousType PerilousType) override;
	virtual void ResetCombatActor_Implementation() override;

	FORCEINLINE UCombatStateComponent* GetCombatStateComponent() const { return CombatStateComp; }
	FORCEINLINE UPostureComponent* GetPostureComponent() const { return PostureComp; }
	FORCEINLINE UCombatAIComponent* GetCombatAIComponent() const { return CombatAIComp; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Combat")
	TObjectPtr<UCombatStateComponent> CombatStateComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Combat")
	TObjectPtr<UPostureComponent> PostureComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Combat")
	TObjectPtr<UWeaponTraceComponent> WeaponTraceComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|AI")
	TObjectPtr<UCombatAIComponent> CombatAIComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Combat")
	TObjectPtr<UMotionWarpingComponent> MotionWarpingComp;

private:
	FTransform InitialSpawnTransform;
	bool bHasCapturedSpawnTransform = false;
};
