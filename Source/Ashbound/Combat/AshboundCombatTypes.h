#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Animation/AnimMontage.h"
#include "AshboundCombatTypes.generated.h"

UENUM(BlueprintType)
enum class EPerilousType : uint8
{
	None    UMETA(DisplayName = "None"),
	Thrust  UMETA(DisplayName = "Thrust (Mikiri)"),
	Sweep   UMETA(DisplayName = "Sweep (Jump-Kick)"),
	Grab    UMETA(DisplayName = "Grab (Dodge)")
};

UENUM(BlueprintType)
enum class EResolveHitOutcome : uint8
{
	Ignored,
	Hit,
	Blocked,
	Deflected,
	Dodged,
	MikiriCountered,
	JumpKickCountered
};

UENUM(BlueprintType)
enum class EBufferedCombatInput : uint8
{
	None,
	LightAttack,
	ChargedThrust,
	Guard,
	Dodge,
	Jump,
	Heal,
	Deathblow,
	Prosthetic
};

UENUM(BlueprintType)
enum class EProstheticType : uint8
{
	LoadedShuriken,
	ShinobiFirecracker,
	FlameVent
};

UENUM(BlueprintType)
enum class EPlayerWeaponType : uint8
{
	Sword      UMETA(DisplayName = "Greystone's Blade (Sword)"),
	WarHammer  UMETA(DisplayName = "Iron War Hammer"),
	BattleAxe  UMETA(DisplayName = "Executioner's Axe")
};

UENUM(BlueprintType)
enum class EPlayerArmorType : uint8
{
	KnightPlate  UMETA(DisplayName = "Knight Plate"),
	Dragonlord   UMETA(DisplayName = "Dragonlord Plate"),
	Novaborn     UMETA(DisplayName = "Novaborn Armor"),
	WhiteTiger   UMETA(DisplayName = "White Tiger Furs")
};

/**
 * Plain UObject-free attack specification used by ResolveHit() and unit tests.
 */
struct ASHBOUND_API FAttackSpec
{
	float HealthDamage = 20.0f;
	float PostureDamage = 15.0f;
	float BlockedHealthChip = 0.0f;
	float BlockedPostureDamage = 22.0f;
	float DeflectedAttackerPostureDamage = 35.0f;
	float MikiriAttackerPostureDamage = 60.0f;
	float JumpKickAttackerPostureDamage = 55.0f;
	float BlockedPushbackImpulse = 320.0f;
	float HitPushbackImpulse = 220.0f;
	float HitstopDuration = 0.055f;
	EPerilousType PerilousType = EPerilousType::None;
	bool bBlockable = true;
	bool bDeflectable = true;
	bool bCausesInterrupt = true;
	bool bAttackerHasSuperArmor = false;
};

/**
 * Snapshot of defender state at the instant of blade contact.
 */
struct ASHBOUND_API FDefenderCombatState
{
	bool bIsAlive = true;
	bool bIsInvulnerable = false;
	bool bHasIFrames = false;
	bool bIsGuarding = false;
	bool bIsAirborne = false;
	bool bIsPerformingJumpKick = false;
	bool bIsDodgingTowardAttacker = false;
	bool bIsInMikiriWindow = false;
	bool bIsHealing = false;
	bool bFacingAttacker = true;
	bool bAllowDeflect = false;
	double GuardPressedTime = -10.0;
	double HitTime = 0.0;
	float EffectiveDeflectWindowSec = 0.15f;
};

struct ASHBOUND_API FResolveHitResult
{
	EResolveHitOutcome Outcome = EResolveHitOutcome::Ignored;
	float DefenderHealthDamage = 0.0f;
	float DefenderPostureDamage = 0.0f;
	float AttackerPostureDamage = 0.0f;
	float PushbackImpulse = 0.0f;
	float HitstopDuration = 0.0f;
	bool bBreakDefenderPosture = false;
	bool bInterruptDefenderAction = false;
	bool bTriggerSteelVFX = false;
};

/**
 * CSV/JSON-backed DataTable row for all player & boss attacks.
 * Montages remain soft references so frame data stays editable in plain text.
 */
USTRUCT(BlueprintType)
struct ASHBOUND_API FAttackFrameDataRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Identity")
	FName AttackId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Animation")
	TSoftObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Animation")
	FName MontageSection = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Animation")
	float PlayRate = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Timing")
	float StartupSec = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Timing")
	float TrackingWindowSec = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Timing")
	float CommitPointSec = 0.20f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Movement")
	float LungeDistance = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Damage")
	float HealthDamage = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Damage")
	float PostureDamage = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Damage")
	float BlockedHealthChip = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Damage")
	float BlockedPostureDamage = 22.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Damage")
	float DeflectedAttackerPostureDamage = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Damage")
	float BlockedPushbackImpulse = 320.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Damage")
	float HitPushbackImpulse = 220.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Feel")
	float HitstopDuration = 0.055f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Rules")
	EPerilousType PerilousType = EPerilousType::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Rules")
	bool bBlockable = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Rules")
	bool bDeflectable = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Rules")
	bool bCausesInterrupt = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Rules")
	bool bAttackerHasSuperArmor = false;

	FAttackSpec ToAttackSpec() const;
};

/**
 * CSV/JSON-backed DataTable row for data-driven C++ enemy & boss AI move selection.
 */
USTRUCT(BlueprintType)
struct ASHBOUND_API FBossMoveRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI")
	FName AttackId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI")
	int32 MinPhase = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI")
	int32 MaxPhase = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI")
	float MinRange = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI")
	float MaxRange = 260.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI")
	float Weight = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI")
	float CooldownSec = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI")
	bool bRequiresPlayerGuarding = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI")
	bool bIsDelayedFeint = false;
};

namespace AshboundCombat
{
	ASHBOUND_API FResolveHitResult ResolveHit(
		const FAttackSpec& Attack,
		const FDefenderCombatState& Defender,
		float DefenderCurrentPosture,
		float DefenderMaxPosture);

	ASHBOUND_API float ComputeEffectiveDeflectWindow(
		float BaseWindowSec,
		float MinWindowSec,
		int32 RecentSpamCount,
		float DecayPerSpamSec);

	ASHBOUND_API float ComputePostureRegenRate(
		float BaseRegenPerSec,
		float CurrentHealth,
		float MaxHealth,
		bool bIsGuarding,
		bool bIsBurning = false);

	ASHBOUND_API const TCHAR* LexToString(EResolveHitOutcome Outcome);
}
