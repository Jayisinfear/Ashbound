#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/AshboundCombatTypes.h"
#include "CombatAIComponent.generated.h"

class UDataTable;
class UCombatStateComponent;
class UPostureComponent;
class AAIController;

UENUM(BlueprintType)
enum class ECombatAIStyle : uint8
{
	Auto,
	Duelist,
	Aggressor,
	Sentinel
};

/**
 * Data-driven C++ AI controller component for Samurai dummies and Multi-Phase Katana Bosses.
 * Reads move weights, ranges, cooldowns, and phase gates from Data/DT_BossMoves.csv with seeded RNG.
 */
UCLASS(ClassGroup = (Ashbound), meta = (BlueprintSpawnableComponent))
class ASHBOUND_API UCombatAIComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatAIComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Data")
	TObjectPtr<UDataTable> MoveDataTable;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Config")
	bool bIsFeelGauntletDummy = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Config")
	bool bAwaitEncounterActivation = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Config")
	float AggroRange = 1400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Config")
	float PreferredCombatDist = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Config", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DeflectReactionChance = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Config", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BlockReactionChance = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Config")
	float DecisionIntervalSec = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Config")
	int32 RandomSeed = 1337;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Archetype")
	ECombatAIStyle CombatStyle = ECombatAIStyle::Auto;

	UFUNCTION(BlueprintPure, Category = "AI|State")
	int32 GetCurrentPhase() const { return CurrentPhase; }

	UFUNCTION(BlueprintPure, Category = "AI|State")
	ECombatAIStyle GetCombatStyle() const { return CombatStyle; }

	UFUNCTION(BlueprintPure, Category = "AI|State")
	bool HasEncounterStarted() const { return bEncounterActivated; }

	UFUNCTION(BlueprintCallable, Category = "AI|State")
	void SetPhase(int32 NewPhase) { CurrentPhase = FMath::Max(1, NewPhase); }

	/** Queues a signature opening attack/chain immediately on Phase 2 transition. */
	UFUNCTION(BlueprintCallable, Category = "AI|State")
	void QueuePhase2TransitionOpener();

	UFUNCTION(BlueprintCallable, Category = "AI|State")
	void OnIncomingDanger(AActor* DangerSource, EPerilousType PerilousType);

	UFUNCTION(BlueprintCallable, Category = "AI|State")
	void ActivateEncounter(AActor* TargetActor);

	UFUNCTION(BlueprintCallable, Category = "AI|State")
	void ResetAI();

	UFUNCTION(BlueprintCallable, Category = "AI|State")
	void SetCinematicPaused(bool bPaused);

private:
	UPROPERTY(Transient)
	TObjectPtr<UCombatStateComponent> CombatStateComp;

	UPROPERTY(Transient)
	TObjectPtr<UPostureComponent> PostureComp;

	TWeakObjectPtr<AActor> TargetPlayer;
	FRandomStream RngStream;
	int32 CurrentPhase = 1;
	bool bEncounterActivated = true;
	bool bCinematicPaused = false;
	bool bPendingCounterRiposte = false;
	bool bWasAttackingLastTick = false;
	FName LastStartedAttackId = NAME_None;
	int32 RemainingComboFollowups = 0;
	TArray<FName> PendingComboQueue;
	int32 LastDummyMoveIndex = -1;
	float BaseDecisionIntervalSec = 0.45f;
	double NextDecisionTime = 0.0;
	double AIGuardReleaseTime = 0.0;
	double NextOrbitFlipTime = 0.0;
	float OrbitSign = 1.0f;

	TMap<FName, double> MoveCooldownReadyTimes;

	UFUNCTION()
	void HandleOwnHitResolved(EResolveHitOutcome Outcome, AActor* Attacker, FVector HitLocation);

	void AcquireTarget();
	void UpdateMovementAndAttacks(double Now);
	const FBossMoveRow* PickWeightedMove(float DistanceToTarget, bool bPlayerGuarding, double Now);
};
