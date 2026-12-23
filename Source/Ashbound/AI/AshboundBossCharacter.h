#pragma once

#include "CoreMinimal.h"
#include "AI/AshboundEnemy.h"
#include "AI/CombatAIComponent.h"
#include "AshboundBossCharacter.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class USkeletalMesh;
class UStaticMeshComponent;
class UDataTable;
class UPointLightComponent;
class UNiagaraComponent;

UENUM(BlueprintType)
enum class EAshboundBossRigType : uint8
{
	Sevarog,
	Kwang,
	Greystone
};

/** Explicit visual and archetype configuration applied to connected-world guardians. */
USTRUCT(BlueprintType)
struct FGuardianBossProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance")
	EAshboundBossRigType RigType = EAshboundBossRigType::Sevarog;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance")
	TObjectPtr<USkeletalMesh> SkinMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance")
	FSoftClassPath AnimBPClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance")
	FSoftObjectPath FeedbackDataPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance")
	FSoftObjectPath WeaponMeshPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance")
	FName WeaponSocketName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance")
	TObjectPtr<UMaterialInterface> RimMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance")
	FLinearColor RimColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance")
	FLinearColor Phase2AuraColor = FLinearColor(0.24f, 0.85f, 0.56f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance", meta = (ClampMin = "0.5", ClampMax = "2.5"))
	float MeshScale = 1.08f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BaseStage2Morph = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BaseStage3Morph = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Phase2Stage2Morph = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Appearance", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Phase2Stage3Morph = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Combat", meta = (ClampMin = "1.0"))
	float MaxHealth = 220.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Combat", meta = (ClampMin = "1.0"))
	float MaxPosture = 160.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Combat")
	ECombatAIStyle CombatStyle = ECombatAIStyle::Auto;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Combat")
	float PreferredCombatDist = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Combat")
	float DecisionIntervalSec = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Combat")
	float DeflectReactionChance = 0.60f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Combat")
	float BlockReactionChance = 0.25f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBossPhaseChanged, int32, NewPhase);

/**
 * Multi-phase Reaper Boss (Sevarog): 2 Deathblow nodes, Phase 2 escalation, perilous mixups,
 * and a clean grounded collapse/ash death sequence (replacing Paragon's floating/spiky Death_front).
 */
UCLASS()
class ASHBOUND_API AAshboundBossCharacter : public AAshboundEnemy
{
	GENERATED_BODY()

public:
	AAshboundBossCharacter();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void ResetCombatActor_Implementation() override;

	UFUNCTION(BlueprintPure, Category = "Boss|Appearance")
	EAshboundBossRigType GetBossRigType() const { return ActiveRigType; }

	/** Schedules a fallback blade trace if the boss's started montage lacks an authored ANS_WeaponTrace notify. */
	void NotifyBossAttackStarted(FName AttackId);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss")
	FText BossDisplayName = NSLOCTEXT("Ashbound", "BossName", "SEVAROG, REAPER OF ASH");

	/** Legacy arena story effects modify global lighting and play Sevarog dialogue. */
	UPROPERTY(EditAnywhere, Category = "Boss")
	bool bUseArenaStoryEffects = true;

	/** A defeated world guardian stays defeated when an idol is rested at. */
	UPROPERTY(Transient)
	bool bWorldGuardianDefeated = false;

	/** Optional visual accent for guardians placed in the connected world. */
	UPROPERTY(EditAnywhere, Category="Boss|Appearance")
	TObjectPtr<UMaterialInterface> GuardianRimMaterial;
	UPROPERTY(EditAnywhere, Category="Boss|Appearance")
	FLinearColor GuardianRimColor = FLinearColor::White;
	UPROPERTY(EditAnywhere, Category="Boss|Appearance")
	FLinearColor Phase2AuraColor = FLinearColor(0.24f, 0.85f, 0.56f, 1.0f);

	UPROPERTY(BlueprintAssignable, Category = "Boss|Events")
	FOnBossPhaseChanged OnBossPhaseChanged;

	/** Applies a real AAA Paragon skin, scale, rim overlay, aura color, vitals, and combat style. */
	UFUNCTION(BlueprintCallable, Category = "Boss|Appearance")
	void ApplyGuardianVisualProfile(const FGuardianBossProfile& Profile);

	/** Brief visual pulse (embers, aura light flare, armor shimmer) used when a world guardian awakens. */
	UFUNCTION(BlueprintCallable, Category = "Boss|Appearance")
	void TriggerAwakenFlourish();

	/** Drives Sevarog's built-in armor-crown morph targets (0..1) safely if supported by the active skin. */
	UFUNCTION(BlueprintCallable, Category = "Boss")
	void SetArmorMorphStage(float Stage2Weight, float Stage3Weight);

private:
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Phase2AuraComp;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ActiveRimMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> GuardianAuraLight;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BossWeaponMeshComp;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> RigAttackDataTable;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> RigMoveDataTable;

	EAshboundBossRigType ActiveRigType = EAshboundBossRigType::Sevarog;
	TSet<FName> AttacksNeedingFallbackTrace;
	TMap<FName, float> FallbackTraceStartupSec;
	FTimerHandle FallbackBossTraceStartHandle;
	FTimerHandle FallbackBossTraceEndHandle;

	float BaseStage2Morph = 0.0f;
	float BaseStage3Morph = 0.0f;
	float Phase2Stage2Morph = 1.0f;
	float Phase2Stage3Morph = 1.0f;
	float ActiveMeshScale = 1.08f;
	float CapsuleSpawnDeltaZ = 0.0f;
	float ConfiguredDecisionIntervalSec = -1.0f;
	float AwakenLightTimer = 0.0f;
	bool bPhase2VisualsActive = false;

	void HideUnwantedClothBones();
	void ApplyWeaponAttachment(const FGuardianBossProfile& Profile);
	void ConfigureRigCombatTables(EAshboundBossRigType RigType);
	void ClearFallbackBossTraceTimers();
	void ApplyRimOverlay(float IntensityMultiplier);
	void EnsureGuardianAuraLight();
	void UpdateAuraLightVisual();

	TWeakObjectPtr<class UExponentialHeightFogComponent> ArenaFogComp;
	TWeakObjectPtr<class UDirectionalLightComponent> ArenaMoonLightComp;
	TWeakObjectPtr<class UPointLightComponent> ArenaMoonPoolComp;
	float BaseFogDensity = 0.0f;
	FLinearColor BaseFogColor = FLinearColor::Black;
	float BaseMoonIntensity = 1.0f;
	FLinearColor BaseMoonPoolColor = FLinearColor::White;
	float BaseMoonPoolIntensity = 1.0f;
	bool bCapturedArenaAtmosphere = false;
	bool bPhase2AtmosphereActive = false;
	float Phase2AtmosphereBlend = 0.0f;
	void CaptureArenaAtmosphere();
	void ApplyArenaAtmosphereBlend(float Alpha);

	FVector InitialMeshRelLocation = FVector(0.0f, 0.0f, -104.0f);
	FRotator InitialMeshRelRotation = FRotator(0.0f, -90.0f, 0.0f);
	bool bCapturedInitialMeshTransform = false;
	bool bBossDeathSequenceActive = false;
	bool bBossDeathAnimPaused = false;
	bool bBossDeathSettleBurstDone = false;
	float BossDeathElapsed = 0.0f;

	UFUNCTION()
	void HandleDeathblowNodesChanged(int32 RemainingNodes, int32 MaxNodes);

	UFUNCTION()
	void HandleBossDied(AActor* DeadActor);
};
