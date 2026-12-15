#pragma once

#include "CoreMinimal.h"
#include "AI/AshboundEnemy.h"
#include "AshboundBossCharacter.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBossPhaseChanged, int32, NewPhase);

/**
 * Multi-phase Katana Boss (Boss v1): 2 Deathblow nodes, Phase 2 escalation, and perilous mixups.
 */
UCLASS()
class ASHBOUND_API AAshboundBossCharacter : public AAshboundEnemy
{
	GENERATED_BODY()

public:
	AAshboundBossCharacter();

	virtual void BeginPlay() override;
	virtual void ResetCombatActor_Implementation() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss")
	FText BossDisplayName = NSLOCTEXT("Ashbound", "BossName", "Kensai of the Ash Gate");

	UPROPERTY(BlueprintAssignable, Category = "Boss|Events")
	FOnBossPhaseChanged OnBossPhaseChanged;

private:
	UFUNCTION()
	void HandleDeathblowNodesChanged(int32 RemainingNodes, int32 MaxNodes);
};
