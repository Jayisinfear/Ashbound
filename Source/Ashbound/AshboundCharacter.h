#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "Combat/AshboundCombatInterfaces.h"
#include "Combat/AshboundCombatTypes.h"
#include "World/AshboundRelicTypes.h"
#include "AshboundCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UCombatStateComponent;
class UPostureComponent;
class UWeaponTraceComponent;
class UInputBufferComponent;
class UMotionWarpingComponent;
class UProstheticComponent;
class UGrappleComponent;
class UStaticMeshComponent;
class AAshboundHorseMount;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

UCLASS(abstract)
class ASHBOUND_API AAshboundCharacter : public ACharacter, public IAshboundDangerReceiver
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCombatStateComponent> CombatStateComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPostureComponent> PostureComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UWeaponTraceComponent> WeaponTraceComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputBufferComponent> InputBufferComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMotionWarpingComponent> MotionWarpingComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Stretch", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UProstheticComponent> ProstheticComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Stretch", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UGrappleComponent> GrappleComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Weapon", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> KatanaMeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Weapon", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> WarHammerMeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Weapon", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> BattleAxeMeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Gear", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> ScabbardMeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Gear", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> HeadgearMeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Gear", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> BackGearMeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Gear", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> LeftPauldronComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Gear", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> RightPauldronComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Visual", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> VisualBodyMesh;

protected:
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> MouseLookAction;

	UPROPERTY(EditAnywhere, Category = "Input|Combat")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditAnywhere, Category = "Input|Combat")
	TObjectPtr<UInputAction> AttackAction;

	UPROPERTY(EditAnywhere, Category = "Input|Combat")
	TObjectPtr<UInputAction> ChargedAttackAction;

	UPROPERTY(EditAnywhere, Category = "Input|Combat")
	TObjectPtr<UInputAction> GuardAction;

	UPROPERTY(EditAnywhere, Category = "Input|Combat")
	TObjectPtr<UInputAction> DodgeAction;

	UPROPERTY(EditAnywhere, Category = "Input|Combat")
	TObjectPtr<UInputAction> LockOnAction;

	UPROPERTY(EditAnywhere, Category = "Input|Combat")
	TObjectPtr<UInputAction> SwitchTargetAction;

	UPROPERTY(EditAnywhere, Category = "Input|Combat")
	TObjectPtr<UInputAction> HealAction;

	UPROPERTY(EditAnywhere, Category = "Input|Combat")
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditAnywhere, Category = "Input|Stretch")
	TObjectPtr<UInputAction> ProstheticAction;

	UPROPERTY(EditAnywhere, Category = "Input|Stretch")
	TObjectPtr<UInputAction> GrappleAction;

	UPROPERTY(EditAnywhere, Category = "Input|Combat")
	TObjectPtr<UInputAction> CombatArtAction;

	UPROPERTY(EditAnywhere, Category = "Input|Stretch")
	TObjectPtr<UInputAction> CycleProstheticAction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Tuning")
	float WalkSpeed = 480.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Tuning")
	float SprintSpeed = 760.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|LockOn")
	float LockOnRange = 1800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|LockOn")
	float LockOnLoSGraceSec = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|LockOn")
	float LockOnCameraInterpSpeed = 10.0f;

public:
	AAshboundCharacter();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void FellOutOfWorld(const UDamageType& DmgType) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	// IAshboundDangerReceiver
	virtual void NotifyDanger_Implementation(const FVector& DangerLocation, AActor* DangerSource, EPerilousType PerilousType) override;
	virtual void NotifyIncomingAttack_Implementation(AActor* Attacker, FName AttackId, EPerilousType PerilousType, float StartupSec) override;

	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoMove(float Right, float Forward);

	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoLook(float Yaw, float Pitch);

	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoJumpStart();

	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoJumpEnd();

	UFUNCTION(BlueprintCallable, Category = "Combat|LockOn")
	void ToggleLockOn();

	UFUNCTION(BlueprintCallable, Category = "Combat|LockOn")
	void ClearLockOn();

	UFUNCTION(BlueprintPure, Category = "Combat|LockOn")
	AActor* GetLockedTarget() const { return LockedTarget.Get(); }

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void EquipWeapon(EPlayerWeaponType NewWeapon, bool bPlayAudio = true);

	UFUNCTION(BlueprintPure, Category = "Inventory")
	EPlayerWeaponType GetEquippedWeapon() const;

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void EquipArmor(EPlayerArmorType NewArmor, bool bPlayAudio = true);

	UFUNCTION(BlueprintPure, Category = "Inventory")
	EPlayerArmorType GetEquippedArmor() const { return EquippedArmor; }

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void SetInventoryOpen(bool bOpen);

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool IsInventoryOpen() const { return bInventoryOpen; }

	UFUNCTION(BlueprintCallable, Category = "Progression")
	void AddAshRunes(int32 Amount);

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetAshRunes() const { return AshRunes; }

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetVigorLevel() const { return VigorLevel; }

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetEnduranceLevel() const { return EnduranceLevel; }

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetStrengthLevel() const { return StrengthLevel; }

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetCharacterLevel() const { return 1 + (VigorLevel - 1) + (EnduranceLevel - 1) + (StrengthLevel - 1); }

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetLevelUpCost() const { return 200 + (GetCharacterLevel() - 1) * 150; }

	/** StatIdx: 0 = Vigor (+15 HP), 1 = Endurance (+12 Stam, +2.5/s regen), 2 = Strength (+5% DMG). */
	UFUNCTION(BlueprintCallable, Category = "Progression")
	bool TryLevelUpStat(int32 StatIdx);

	void ApplyStatLevels(int32 InVigor, int32 InEndurance, int32 InStrength, int32 InAshRunes);
	void SetWorldRelic(EAshboundRelic Relic);
	UFUNCTION(BlueprintPure, Category = "Relic")
	EAshboundRelic GetWorldRelic() const { return WorldRelic; }
	int32 GetRecentAshGain(float& OutRemainingAlpha) const;

	/** Triggers a short cinematic fog-wall stride when entering the boss sanctum. */
	void TriggerFogGateWalkThrough(float DurationSec = 1.05f);

	/** Refreshes the safe exploration fallback transform after fast travel or teleport. */
	void ResetExplorationSafeTransform();

	/** Summons/mounts or dismounts/dismisses the Torrent-style armored Warhorse ([H]). */
	UFUNCTION(BlueprintCallable, Category = "Mount")
	void ToggleHorseMount();

	UFUNCTION(BlueprintPure, Category = "Mount")
	bool IsMounted() const { return ActiveMount.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "Mount")
	AAshboundHorseMount* GetActiveMount() const { return ActiveMount.Get(); }

	UFUNCTION(BlueprintCallable, Category = "Mount")
	void TriggerHorseRear();

	FORCEINLINE UStaticMeshComponent* GetBattleAxeMeshComponent() const { return BattleAxeMeshComp; }

	FORCEINLINE USpringArmComponent* GetCameraBoom() const { return CameraBoom; }
	FORCEINLINE UCameraComponent* GetFollowCamera() const { return FollowCamera; }
	FORCEINLINE UCombatStateComponent* GetCombatStateComponent() const { return CombatStateComp; }
	FORCEINLINE UPostureComponent* GetPostureComponent() const { return PostureComp; }
	FORCEINLINE UWeaponTraceComponent* GetWeaponTraceComponent() const { return WeaponTraceComp; }
	FORCEINLINE UStaticMeshComponent* GetKatanaMeshComponent() const { return KatanaMeshComp; }
	FORCEINLINE UStaticMeshComponent* GetWarHammerMeshComponent() const { return WarHammerMeshComp; }
	FORCEINLINE UStaticMeshComponent* GetScabbardMeshComponent() const { return ScabbardMeshComp; }
	FORCEINLINE UStaticMeshComponent* GetHeadgearMeshComponent() const { return HeadgearMeshComp; }
	FORCEINLINE UStaticMeshComponent* GetBackGearMeshComponent() const { return BackGearMeshComp; }
	FORCEINLINE UStaticMeshComponent* GetLeftPauldronComponent() const { return LeftPauldronComp; }
	FORCEINLINE UStaticMeshComponent* GetRightPauldronComponent() const { return RightPauldronComp; }
	FORCEINLINE USkeletalMeshComponent* GetVisualBodyMesh() const { return VisualBodyMesh; }

protected:
	void Move(const FInputActionValue& Value);
	void ClearMoveInput();
	void Look(const FInputActionValue& Value);
	void OnSprintStart();
	void OnSprintEnd();
	void OnAttackPressed();
	void OnChargedAttackPressed();
	void OnGuardPressed();
	void OnGuardReleased();
	void OnDodgePressed();
	void OnDodgeReleased();
	bool bShiftGallopHeld = false;
	bool bCtrlGallopHeld = false;
	void OnLockOnPressed();
	void OnSwitchTarget(const FInputActionValue& Value);
	void OnHealPressed();
	void OnInteractPressed();
	void OnProstheticPressed();
	void OnCycleProstheticPressed();
	void OnCombatArtPressed();
	void OnGrapplePressed();

private:
	FTransform LastExplorationSafeTransform = FTransform::Identity;
	float ExplorationGroundCheckTimer = 0.f;
	bool bHasExplorationSafeTransform = false;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> RelicMesh;
	EAshboundRelic WorldRelic = EAshboundRelic::None;
	FVector2D LastMoveInput = FVector2D::ZeroVector;
	TWeakObjectPtr<AActor> LockedTarget;
	float OccludedSeconds = 0.0f;
	float ImpactFOVPunch = 0.0f;
	bool bIsSprinting = false;
	bool bGuardInputHeld = false;
	bool bChargingHeavy = false;
	bool bInventoryOpen = false;
	TWeakObjectPtr<AAshboundHorseMount> ActiveMount;
	EPlayerArmorType EquippedArmor = EPlayerArmorType::KnightPlate;
	float BaseMaxHealth = 120.0f;
	float BaseMaxStamina = 100.0f;
	float BaseStaminaRegen = 36.0f;
	int32 AshRunes = 0;
	int32 VigorLevel = 1;
	int32 EnduranceLevel = 1;
	int32 StrengthLevel = 1;
	int32 RecentAshGainAmount = 0;
	double RecentAshGainEndWorldTime = 0.0;
	float FootstepTimer = 0.0f;
	float FogGateWalkRemaining = 0.0f;
	double HeavyChargeStartWorldTime = 0.0;
	bool bRestoreCameraLagNextTick = false;
	TSharedPtr<struct FStreamableHandle> ArmorPreloadHandle;
	bool bDeathblowCameraActive = false;
	bool bDeathblowSlowMoApplied = false;
	bool bDeathblowImpactPunchDone = false;
	bool bPreDeathblowCameraLag = true;
	float PreDeathblowTimeDilation = 1.0f;
	float DeathblowOrbitStartYaw = 0.0f;
	float DeathblowBaseArm = 445.0f;
	float DeathblowBaseFOV = 86.0f;
	FVector DeathblowBaseOffset = FVector(0.0f, 78.0f, 96.0f);
	double LastRealTickWallTime = 0.0;

	UFUNCTION()
	void HandleOwnCombatHitResolved(EResolveHitOutcome Outcome, AActor* Attacker, FVector HitLocation);

	AActor* FindBestLockOnTarget(float ScreenDirBias = 0.0f) const;
	void UpdateDeathblowCutsceneCamera(float RealDelta);
	void RestoreDeathblowTimeDilation();
	void UpdateLockOnCamera(float DeltaSeconds);
	void UpdateMovementOrientation(float DeltaSeconds);
	void EnforceMeleeCapsuleSeparation(float DeltaSeconds);
	void ValidateInputBindings() const;
};
