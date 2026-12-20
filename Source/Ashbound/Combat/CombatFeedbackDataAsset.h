#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/AshboundCombatTypes.h"
#include "CombatFeedbackDataAsset.generated.h"

class UNiagaraSystem;
class USoundBase;
class USoundAttenuation;
class UCameraShakeBase;
class UAnimMontage;
class UDataTable;

/**
 * Decouples combat feedback assets (Niagara, SFX, camera shakes, reaction montages)
 * from C++ logic so Phase 2.5 Feel Gauntlet works immediately with optional assets.
 */
UCLASS(BlueprintType)
class ASHBOUND_API UCombatFeedbackDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	TObjectPtr<UNiagaraSystem> DeflectSparkVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	TObjectPtr<UNiagaraSystem> BlockSparkVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	TObjectPtr<UNiagaraSystem> FleshHitVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	TObjectPtr<UNiagaraSystem> PerilousWarningVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	TObjectPtr<UNiagaraSystem> DeathblowVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	TObjectPtr<UNiagaraSystem> FlameVentVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	TObjectPtr<UNiagaraSystem> FirecrackerVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	TObjectPtr<UNiagaraSystem> ParryGlintVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX")
	TObjectPtr<UNiagaraSystem> PerilousGlintVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> DeflectClangSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> BlockThudSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> FleshSlashSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> MikiriStompSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> PerilousAlertSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> DeathblowSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> KatanaWhooshSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> DashStepSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> HammerWhooshSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> HammerImpactSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> AxeWhooshSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> RollClothSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> PoiseBreakSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> EnemyGruntSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> BossRoarSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> LevelUpSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> BossDeathSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> UIOpenSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> UIEquipSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> UIEquipHammerSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Ambient")
	TObjectPtr<USoundBase> AmbWindLoopSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Ambient")
	TObjectPtr<USoundBase> AmbFireLoopSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Ambient")
	TObjectPtr<USoundBase> AmbCrowsSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Ambient")
	TObjectPtr<USoundBase> BossMusicLoopSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Ambient")
	TObjectPtr<USoundBase> BossMusicPercSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Ambient")
	TObjectPtr<USoundBase> BossGateStingerSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Foley")
	TObjectPtr<USoundBase> FootstepSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Foley")
	TObjectPtr<USoundBase> FootstepStoneSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Foley")
	TObjectPtr<USoundBase> FootstepDirtSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Foley")
	TObjectPtr<USoundBase> FootstepWoodSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Foley")
	TObjectPtr<USoundBase> FootstepFoliageSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Combat")
	TObjectPtr<USoundBase> WallClankSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Combat")
	TObjectPtr<USoundBase> BossFeintGlintSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Spatial")
	TObjectPtr<USoundAttenuation> CombatAttenuation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Spatial")
	TObjectPtr<USoundAttenuation> FootstepAttenuation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Vocals")
	TObjectPtr<USoundBase> HurtEffortSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Vocals")
	TObjectPtr<USoundBase> SwingEffortSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Vocals")
	TObjectPtr<USoundBase> DeathEffortSFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX|Niagara")
	TObjectPtr<UNiagaraSystem> SwordTrailVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX|Niagara")
	TObjectPtr<UNiagaraSystem> HammerTrailVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX|Niagara")
	TObjectPtr<UNiagaraSystem> HammerSlamImpactVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX|Niagara")
	TObjectPtr<UNiagaraSystem> BossPhase2AuraVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX|Niagara")
	TObjectPtr<UNiagaraSystem> AshEmbersVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX|Niagara")
	TObjectPtr<UNiagaraSystem> DodgeDustVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX|Niagara")
	TObjectPtr<UNiagaraSystem> AmbientAshVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "VFX|Niagara")
	TObjectPtr<UNiagaraSystem> WallClankSparkVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	TSubclassOf<UCameraShakeBase> DeflectCameraShake;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	TSubclassOf<UCameraShakeBase> HeavyHitCameraShake;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	TSubclassOf<UCameraShakeBase> AxeHitCameraShake;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	TSubclassOf<UCameraShakeBase> HammerSlamCameraShake;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	TSubclassOf<UCameraShakeBase> WallClankCameraShake;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> DeflectRecoilMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> HitReactMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> PostureBrokenMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> DeathblowAttackerMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> DeathblowVictimCollapseMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> HealDrinkMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> DodgeMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> JumpKickMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> ParrySuccessMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> DeathMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> ProstheticCastMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages|Hammer")
	TObjectPtr<UAnimMontage> HammerLight1Montage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages|Hammer")
	TObjectPtr<UAnimMontage> HammerLight2Montage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages|Hammer")
	TObjectPtr<UAnimMontage> HammerHeavyMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages|Hammer")
	TObjectPtr<UAnimMontage> HammerChargeMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages|Axe")
	TObjectPtr<UAnimMontage> AxeLight1Montage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages|Axe")
	TObjectPtr<UAnimMontage> AxeLight2Montage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages|Axe")
	TObjectPtr<UAnimMontage> AxeHeavyMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages|Axe")
	TObjectPtr<UAnimMontage> AxeChargeMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages|Dodge")
	TObjectPtr<UAnimMontage> DodgeBackMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages|Dodge")
	TObjectPtr<UAnimMontage> DodgeLeftMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages|Dodge")
	TObjectPtr<UAnimMontage> DodgeRightMontage;
};

namespace AshboundData
{
	/**
	 * Loads a CSV file from <ProjectDir>/Data/<FileName> into a runtime UDataTable
	 * so tuning data lives in text files rather than binary .uasset files.
	 */
	ASHBOUND_API UDataTable* LoadCsvTable(UObject* Outer, UScriptStruct* RowStruct, const FString& RelativeDataPath);
}
