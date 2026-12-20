#pragma once

#include "CoreMinimal.h"
#include "AI/AshboundEnemy.h"
#include "AshboundBossCharacter.generated.h"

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
	virtual void Tick(float DeltaSeconds) override;
	virtual void ResetCombatActor_Implementation() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss")
	FText BossDisplayName = NSLOCTEXT("Ashbound", "BossName", "SEVAROG, REAPER OF ASH");

	UPROPERTY(BlueprintAssignable, Category = "Boss|Events")
	FOnBossPhaseChanged OnBossPhaseChanged;

	/** Drives Sevarog's built-in armor-crown morph targets (0..1) for cutscenes and Phase II escalation. */
	UFUNCTION(BlueprintCallable, Category = "Boss")
	void SetArmorMorphStage(float Stage2Weight, float Stage3Weight);

private:
	UPROPERTY(Transient)
	TObjectPtr<class UNiagaraComponent> Phase2AuraComp;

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
