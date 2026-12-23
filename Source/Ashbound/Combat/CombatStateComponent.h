#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Combat/AshboundCombatTypes.h"
#include "CombatStateComponent.generated.h"

class UDataTable;
class UCombatFeedbackDataAsset;
class UPostureComponent;
class UInputBufferComponent;
class UWeaponTraceComponent;
class UAnimMontage;
class ACharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCombatHitResolved, EResolveHitOutcome, Outcome, AActor*, Attacker, FVector, HitLocation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPerilousTelegraph, EPerilousType, PerilousType, AActor*, SourceActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnIncomingAttackTelegraph, AActor*, Attacker, FName, AttackId, EPerilousType, PerilousType, float, StartupSec);

/**
 * Orchestrates orthogonal Action/Status GameplayTags, ResolveHit(), actor-only Hitstop,
 * MotionWarping Deathblows, Healing Gourd rules, and CSV-backed attack frame data.
 */
UCLASS(ClassGroup = (Ashbound), meta = (BlueprintSpawnableComponent))
class ASHBOUND_API UCombatStateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatStateComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Optional DataTable asset override; if null, loads Data/DT_AttackData.csv at BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Data")
	TObjectPtr<UDataTable> AttackDataTable;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Feedback")
	TObjectPtr<UCombatFeedbackDataAsset> FeedbackData;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Tuning")
	float PostureBrokenDurationSec = 2.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Tuning")
	float DeathblowMaxRange = 240.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Tuning")
	float DeathblowWarpOffset = 105.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Tuning")
	bool bConsumeGourdOnStart = true;

	/** Pure Elden Ring default (false): dodge-roll + stamina + charged heavy + stance break, no Sekiro deflect/parry. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Tuning")
	bool bEnableSekiroDeflect = false;

	/** When true, HandleActorDied skips playing FeedbackData->DeathMontage so custom boss death sequences can drive the pose cleanly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Tuning")
	bool bSkipDefaultDeathMontage = false;

	UFUNCTION(BlueprintPure, Category = "Combat|Weapon")
	EPlayerWeaponType GetEquippedWeapon() const { return EquippedWeapon; }

	UFUNCTION(BlueprintCallable, Category = "Combat|Weapon")
	void SetEquippedWeapon(EPlayerWeaponType NewWeapon);

	UFUNCTION(BlueprintPure, Category = "Combat|Weapon")
	float GetWeaponDamageMultiplier() const { return WeaponDamageMultiplier; }

	UFUNCTION(BlueprintPure, Category = "Combat|Weapon")
	float GetWeaponPostureMultiplier() const { return WeaponPostureMultiplier; }

	UFUNCTION(BlueprintPure, Category = "Combat|Weapon")
	float GetWeaponSpeedMultiplier() const { return WeaponSpeedMultiplier; }

	UFUNCTION(BlueprintPure, Category = "Combat|Weapon")
	float GetWeaponStaminaMultiplier() const { return WeaponStaminaMultiplier; }

	UFUNCTION(BlueprintCallable, Category = "Combat|Armor")
	void SetArmorMultipliers(float InDamageTakenMult, float InPostureTakenMult, float InRollSpeedMult);

	UFUNCTION(BlueprintCallable, Category = "Combat|Stats")
	void SetStrengthMultiplier(float InStrengthDamageMult) { StrengthDamageMultiplier = FMath::Clamp(InStrengthDamageMult, 0.5f, 3.0f); }

	UFUNCTION(BlueprintPure, Category = "Combat|Stats")
	float GetStrengthMultiplier() const { return StrengthDamageMultiplier; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Audio")
	float SFXVolumeScale = 1.0f;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnCombatHitResolved OnCombatHitResolved;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnPerilousTelegraph OnPerilousTelegraph;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnIncomingAttackTelegraph OnIncomingAttackTelegraph;

	// --- Tag & State Queries ---
	UFUNCTION(BlueprintPure, Category = "Combat|Tags")
	const FGameplayTagContainer& GetActiveTags() const { return ActiveTags; }

	UFUNCTION(BlueprintPure, Category = "Combat|Tags")
	bool HasTag(FGameplayTag Tag) const { return ActiveTags.HasTag(Tag); }

	void AddStatusTag(FGameplayTag Tag);
	void RemoveStatusTag(FGameplayTag Tag);

	UFUNCTION(BlueprintPure, Category = "Combat|Targeting")
	AActor* GetCurrentTarget() const { return CurrentTarget.Get(); }

	UFUNCTION(BlueprintCallable, Category = "Combat|Targeting")
	void SetCurrentTarget(AActor* NewTarget) { CurrentTarget = NewTarget; }

	// --- Notify Helpers ---
	bool IsAttackCommitted() const { return bAttackCommitted; }
	FName GetActiveAttackId() const { return ActiveAttackId; }
	void MarkAttackCommitted() { bAttackCommitted = true; }
	void SetMikiriWindowActive(bool bActive) { bMikiriWindowActive = false; }
	void SetComboWindowOpen(bool bOpen, const UAnimSequenceBase* SourceAnim = nullptr);

	// --- Player / AI Actions ---
	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	bool TryStartLightAttack();

	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	bool TryStartAttackById(FName AttackId);

	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	bool TryStartChargedThrust();

	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	bool TryStartHeavyAttack(bool bCharged);

	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	bool TryStartCombatArt();

	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	void ApplyBriefHitStun(float DurationSec = 1.25f);

	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	bool TryStartGuard();

	/** Re-enters guard state without recording a fresh deflect press timestamp (when RMB remains held). */
	void TryResumeHeldGuard();

	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	void StopGuard();

	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	void InterruptCurrentAction();

	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	void NotifyResurrected();

	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	bool TryStartDodge(FVector DodgeWorldDir);

	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	bool TryStartHeal();

	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	bool TryStartDeathblow(AActor* Victim);

	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	bool TryStartJumpKick();

	UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
	void ResetToIdle();

	UFUNCTION(BlueprintPure, Category = "Combat|Actions")
	bool IsPerformingDeathblow() const;

	UFUNCTION(BlueprintPure, Category = "Combat|Actions")
	AActor* GetActiveDeathblowVictim() const { return ActiveDeathblowVictim.Get(); }

	UFUNCTION(BlueprintPure, Category = "Combat|Actions")
	bool HasDeathblowImpactTriggered() const { return bDeathblowImpactTriggered; }

	float GetDeathblowElapsedRealTime() const;

	/** Faction helper: player faction vs enemy faction. Enemies never damage other enemies. */
	static bool IsPlayerFactionActor(const AActor* Actor);
	static bool AreActorsHostile(const AActor* A, const AActor* B);

	UFUNCTION(BlueprintPure, Category = "Combat|Actions")
	bool CanStartAction() const;

	// --- Hit Delivery & Resolution ---
	void DeliverBladeHitTo(AActor* DefenderActor, const FVector& HitLocation, FName AttackId);
	FResolveHitResult ReceiveBladeHit(AActor* AttackerActor, const FAttackFrameDataRow& AttackRow, const FVector& HitLocation);
	void HandleWallClank(const FVector& ClankLocation, const FVector& ClankNormal);
	void TriggerDelayedFeintHold(float DelayBeforeHoldSec = 0.14f, float HoldDurationSec = 0.42f);

	void ExecutePendingDeathblowCollapse();
	void BroadcastPerilousTelegraph(EPerilousType Type, AActor* SourceActor);
	void BroadcastIncomingAttackTelegraph(AActor* Attacker, FName AttackId, EPerilousType Type, float StartupSec);
	bool TryPlayProstheticCastAnimation();

	const FAttackFrameDataRow* FindAttackRow(FName AttackId) const;
	void TriggerActorHitstop(AActor* OtherActor, float DurationSec);

private:
	UPROPERTY(Transient)
	TObjectPtr<ACharacter> OwnerCharacter;

	UPROPERTY(Transient)
	TObjectPtr<UPostureComponent> PostureComp;

	UPROPERTY(Transient)
	TObjectPtr<UInputBufferComponent> InputBufferComp;

	UPROPERTY(Transient)
	TObjectPtr<UWeaponTraceComponent> WeaponTraceComp;

	FGameplayTagContainer ActiveTags;
	TWeakObjectPtr<AActor> CurrentTarget;
	TWeakObjectPtr<AActor> PendingDeathblowVictim;
	TWeakObjectPtr<AActor> ActiveDeathblowVictim;
	TWeakObjectPtr<UAnimMontage> ActiveAttackMontage;
	double DeathblowStartWallTime = 0.0;
	bool bDeathblowImpactTriggered = false;
	bool bDeathblowIsBackstab = false;

	int32 ComboIndex = 0;
	double LastLightAttackEndWorldTime = 0.0;
	FName ActiveAttackId = NAME_None;
	EPlayerWeaponType EquippedWeapon = EPlayerWeaponType::Sword;
	float WeaponDamageMultiplier = 1.0f;
	float WeaponPostureMultiplier = 1.0f;
	float WeaponSpeedMultiplier = 1.0f;
	float WeaponStaminaMultiplier = 1.0f;
	float ArmorDamageTakenMultiplier = 1.0f;
	float ArmorPostureTakenMultiplier = 1.0f;
	float ArmorRollSpeedMultiplier = 1.0f;
	float StrengthDamageMultiplier = 1.0f;
	double LastGruntWorldTime = -10.0;
	bool bAttackCommitted = false;
	bool bComboWindowOpen = false;
	bool bMikiriWindowActive = false;
	bool bDodgingTowardTarget = false;
	bool bHealAppliedThisDrink = false;

	// AI guard timestamp support (players use UInputBufferComponent)
	double AIGuardPressedTime = -10.0;

	// Real-time actor hitstop state (uses FPlatformTime::Seconds, never GlobalTimeDilation)
	bool bHitstopActive = false;
	double HitstopEndWallTime = 0.0;
	float PreHitstopTimeDilation = 1.0f;

	// Dodge friction override state
	bool bDodgeFrictionApplied = false;
	float PreDodgeGroundFriction = 8.0f;
	float PreDodgeBrakingDecel = 2000.0f;

	// Attack & warning lifecycle guards
	uint64 ActionGeneration = 0;
	uint64 PerilousWarningGeneration = 0;
	uint64 HitStunGeneration = 0;
	FTimerHandle FallbackTraceStartHandle;
	FTimerHandle FallbackTraceEndHandle;
	FTimerHandle DodgeIFramesEndHandle;
	FTimerHandle ParryGlintCueHandle;
	FTimerHandle ResurrectInvulnHandle;
	FTimerHandle PerilousClearHandle;
	FTimerHandle HitStunClearHandle;
	FTimerHandle DelayedFeintStartHandle;
	FTimerHandle DelayedFeintEndHandle;
	FTimerHandle HammerShockHandle;
	float SavedPreFeintPlayRate = 1.0f;
	TWeakObjectPtr<UAnimMontage> FeintMontage;

	// Timers for non-montage action fallbacks & posture break recovery
	uint64 TimedActionGeneration = 0;
	double ActionEndWorldTime = 0.0;
	double PostureBreakEndWorldTime = 0.0;

	void ExtendPostureBreakWindow(double MinEndWorldTime);
	void ClearActionTags();
	void ClearFallbackTraceTimers();
	void StopAllOwnerMontages(float BlendOut = 0.08f);
	void PrepareActionTransition(bool bStopMontages = true);
	void RestoreDodgeFriction();
	void RestoreHitstop();
	void SetActionDeadline(double EndWorldTime);
	bool PlayAttackMontageOrFallback(const FAttackFrameDataRow& Row, float& OutEffectivePlayRate);
	void ApplyAttackLunge(float Distance);
	void SpawnFeedback(EResolveHitOutcome Outcome, const FVector& Location, bool bAttackerUsedHammer = false, FName AttackId = NAME_None, bool bAttackerUsedHeavyWeapon = false);
	void HandleBufferedInputIfReady();

	void FinishActiveAction(uint64 ExpectedGenToken);
	void OnAttackMontageEnded(UAnimMontage* Montage, bool bInterrupted, uint64 GenToken);

	UFUNCTION()
	void HandlePostureBroken(AActor* BrokenActor);

	UFUNCTION()
	void HandleActorDied(AActor* DeadActor);
};
