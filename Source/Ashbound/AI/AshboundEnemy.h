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
class UStaticMeshComponent;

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
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual void NotifyDanger_Implementation(const FVector& DangerLocation, AActor* DangerSource, EPerilousType PerilousType) override;
	virtual void ResetCombatActor_Implementation() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|World")
	bool bWorldEnemy = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|World", meta = (ClampMin = "0.0"))
	float PatrolLeashRadius = 2200.0f;

	UFUNCTION(BlueprintPure, Category = "AI|World")
	bool IsWorldEnemy() const { return bWorldEnemy; }

	UFUNCTION(BlueprintPure, Category = "AI|World")
	FVector GetHomeLocation() const { return bHasCapturedSpawnTransform ? InitialSpawnTransform.GetLocation() : GetActorLocation(); }

	FORCEINLINE UCombatStateComponent* GetCombatStateComponent() const { return CombatStateComp; }
	FORCEINLINE UPostureComponent* GetPostureComponent() const { return PostureComp; }
	FORCEINLINE UWeaponTraceComponent* GetWeaponTraceComponent() const { return WeaponTraceComp; }
	FORCEINLINE UCombatAIComponent* GetCombatAIComponent() const { return CombatAIComp; }
	FORCEINLINE UStaticMeshComponent* GetKatanaMeshComponent() const { return KatanaMeshComp; }
	FORCEINLINE UStaticMeshComponent* GetScabbardMeshComponent() const { return ScabbardMeshComp; }
	FORCEINLINE UStaticMeshComponent* GetHeadgearMeshComponent() const { return HeadgearMeshComp; }
	FORCEINLINE UStaticMeshComponent* GetBackGearMeshComponent() const { return BackGearMeshComp; }
	FORCEINLINE UStaticMeshComponent* GetLeftPauldronComponent() const { return LeftPauldronComp; }
	FORCEINLINE UStaticMeshComponent* GetRightPauldronComponent() const { return RightPauldronComp; }
	FORCEINLINE USkeletalMeshComponent* GetVisualBodyMesh() const { return VisualBodyMesh; }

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

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Weapon")
	TObjectPtr<UStaticMeshComponent> KatanaMeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Gear")
	TObjectPtr<UStaticMeshComponent> ScabbardMeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Gear")
	TObjectPtr<UStaticMeshComponent> HeadgearMeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Gear")
	TObjectPtr<UStaticMeshComponent> BackGearMeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Gear")
	TObjectPtr<UStaticMeshComponent> LeftPauldronComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Gear")
	TObjectPtr<UStaticMeshComponent> RightPauldronComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Visual")
	TObjectPtr<USkeletalMeshComponent> VisualBodyMesh;

private:
	FTransform InitialSpawnTransform;
	bool bHasCapturedSpawnTransform = false;
};
