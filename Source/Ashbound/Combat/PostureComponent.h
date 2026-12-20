#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PostureComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnVitalsChanged, float, Health, float, MaxHealth, float, Posture, float, MaxPosture);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPostureBroken, AActor*, BrokenActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDeathblowNodesChanged, int32, RemainingNodes, int32, MaxNodes);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCombatActorDied, AActor*, DeadActor);

/**
 * Shared Health, Posture, Deathblow nodes, and Healing Gourd component for Player, Enemies, and Bosses.
 */
UCLASS(ClassGroup = (Ashbound), meta = (BlueprintSpawnableComponent))
class ASHBOUND_API UPostureComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPostureComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals")
	float MaxHealth = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals")
	float MaxPosture = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals")
	float BasePostureRegenPerSec = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals")
	float PostureRegenDelaySec = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals|Stamina")
	float MaxStamina = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals|Stamina")
	float StaminaRegenPerSec = 36.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals|Stamina")
	float StaminaRegenDelaySec = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals")
	int32 MaxDeathblowNodes = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Healing")
	int32 MaxGourdCharges = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Healing")
	float HealPerGourd = 55.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stretch|Resurrection")
	int32 MaxResurrectionNodes = 1;

	UPROPERTY(BlueprintAssignable, Category = "Vitals|Events")
	FOnVitalsChanged OnVitalsChanged;

	UPROPERTY(BlueprintAssignable, Category = "Vitals|Events")
	FOnPostureBroken OnPostureBroken;

	UPROPERTY(BlueprintAssignable, Category = "Vitals|Events")
	FOnDeathblowNodesChanged OnDeathblowNodesChanged;

	UPROPERTY(BlueprintAssignable, Category = "Vitals|Events")
	FOnCombatActorDied OnActorDied;

	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetHealth() const { return CurrentHealth; }

	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetPosture() const { return CurrentPosture; }

	UFUNCTION(BlueprintPure, Category = "Vitals|Stamina")
	float GetStamina() const { return CurrentStamina; }

	UFUNCTION(BlueprintPure, Category = "Vitals|Stamina")
	bool HasStamina() const { return CurrentStamina > 0.5f; }

	UFUNCTION(BlueprintCallable, Category = "Vitals|Stamina")
	bool TryConsumeStamina(float Amount);

	UFUNCTION(BlueprintPure, Category = "Vitals")
	int32 GetRemainingDeathblowNodes() const { return RemainingDeathblowNodes; }

	UFUNCTION(BlueprintPure, Category = "Healing")
	int32 GetRemainingGourdCharges() const { return RemainingGourdCharges; }

	UFUNCTION(BlueprintPure, Category = "Stretch|Resurrection")
	int32 GetRemainingResurrectionNodes() const { return RemainingResurrectionNodes; }

	UFUNCTION(BlueprintPure, Category = "Vitals")
	bool IsAlive() const { return !bIsDead; }

	UFUNCTION(BlueprintPure, Category = "Vitals")
	bool IsPostureBroken() const { return bIsPostureBroken; }

	UFUNCTION(BlueprintCallable, Category = "Vitals")
	void ApplyHealthDamage(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Vitals")
	bool ApplyPostureDamage(float Amount, bool bAllowPostureBreak = true);

	UFUNCTION(BlueprintCallable, Category = "Vitals")
	void ClearPostureBreak();

	UFUNCTION(BlueprintCallable, Category = "Vitals")
	bool ConsumeDeathblowNode();

	UFUNCTION(BlueprintCallable, Category = "Healing")
	bool TryConsumeGourdCharge();

	UFUNCTION(BlueprintCallable, Category = "Healing")
	void ApplyHealAmount(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Stretch|Resurrection")
	bool TryConsumeResurrection();

	UFUNCTION(BlueprintCallable, Category = "Vitals")
	void RestoreAll();

	UFUNCTION(BlueprintCallable, Category = "Vitals")
	void ClampHealthToMax();

	UFUNCTION(BlueprintCallable, Category = "Vitals|Stamina")
	void ClampStaminaToMax();

	UFUNCTION(BlueprintPure, Category = "Vitals")
	bool IsBurning() const { return bBurning; }

	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetLastDamageTaken() const { return LastDamageTakenAmount; }

	UFUNCTION(BlueprintCallable, Category = "Vitals")
	void SetGuardingState(bool bInGuarding) { bGuarding = bInGuarding; }

	UFUNCTION(BlueprintCallable, Category = "Vitals")
	void SetBurningState(bool bInBurning);

private:
	float CurrentHealth = 100.0f;
	float CurrentPosture = 0.0f;
	float CurrentStamina = 100.0f;
	float LastDamageTakenAmount = 0.0f;
	int32 RemainingDeathblowNodes = 1;
	int32 RemainingGourdCharges = 3;
	int32 RemainingResurrectionNodes = 1;

	bool bIsDead = false;
	bool bIsPostureBroken = false;
	bool bGuarding = false;
	bool bBurning = false;
	double LastPostureHitTime = -10.0;
	double LastStaminaUseTime = -10.0;
	double BurnEndWorldTime = 0.0;
	double NextBurnTickWorldTime = 0.0;

	void BroadcastVitals();
};
