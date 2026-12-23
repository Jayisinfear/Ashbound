#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Combat/AshboundCombatInterfaces.h"
#include "AshboundCreatureBoss.generated.h"

class UPostureComponent;
class UAnimSequence;
class UPointLightComponent;
class UNiagaraComponent;
class UNiagaraSystem;

UENUM(BlueprintType)
enum class EAshboundCreatureKind : uint8
{
	AshwingDrake,
	GiantSpiderQueen,
	GiantSpiderMinion,
	DireWolfAlpha,
	DireWolf
};

/**
 * Self-contained real skeletal creature boss & minion actor (Ashwing Drake wyvern,
 * Vexis Broodweaver spider queen, spider minions, Fenrir dire wolf alpha, wolf pack).
 * Reuses UPostureComponent so HUD boss bar, lock-on, weapon traces, shurikens & Ash rewards all integrate cleanly!
 */
UCLASS()
class ASHBOUND_API AAshboundCreatureBoss : public ACharacter, public IResettableCombatActor
{
	GENERATED_BODY()

public:
	AAshboundCreatureBoss();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void ResetCombatActor_Implementation() override;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Creature")
	EAshboundCreatureKind CreatureKind = EAshboundCreatureKind::AshwingDrake;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Creature")
	FName GuardianId;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Creature")
	FText DisplayName = NSLOCTEXT("Ashbound", "DrakeName", "ASHWING, THE CINDER DRAKE");

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Creature")
	bool bIsBoss = true;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Creature")
	int32 AshReward = 2200;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Creature")
	float AggroRange = 3600.0f;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Creature")
	float LeashRadius = 5600.0f;

	UFUNCTION(BlueprintPure, Category = "Creature")
	UPostureComponent* GetPostureComponent() const { return PostureComp; }

	UFUNCTION(BlueprintPure, Category = "Creature")
	bool IsEncounterActive() const { return bEncounterActive; }

	UFUNCTION(BlueprintPure, Category = "Creature")
	bool IsCreatureAlive() const;

	/** Receives weapon / mounted slash / shuriken hits directly. */
	UFUNCTION(BlueprintCallable, Category = "Creature")
	void ReceiveCreatureDamage(AActor* Attacker, float Damage, float PostureDamage, const FVector& HitLocation);

private:
	enum class EAIState : uint8
	{
		Dormant,
		IntroRoar,
		Pursuit,
		BiteWindup,
		BiteRecover,
		Takeoff,
		AerialSwoop,
		Landing,
		Dead
	};

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPostureComponent> PostureComp;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UNiagaraComponent> BreathVFXComp;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> CreatureLight;

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimIdle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimWalk;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimRun;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimRoar;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimBite;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimTakeoff;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimFly;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimDeath;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> CurrentAnim;
	UPROPERTY(Transient) TObjectPtr<UNiagaraSystem> ImpactVFX;

	FTransform HomeTransform;
	bool bHomeCaptured = false;
	bool bEncounterActive = false;
	bool bDefeatedRecorded = false;
	bool bHitAppliedThisBite = false;
	EAIState State = EAIState::Dormant;
	float StateTimer = 0.0f;
	float GroundZ = 0.0f;
	float OrbitAngle = 0.0f;
	float FireDamageTickTimer = 0.0f;
	float AttackCooldown = 1.0f;
	float AerialCooldown = 9.0f;
	float BaseMeshScale = 1.0f;
	float BiteRange = 460.0f;
	float BiteDamage = 24.0f;
	float MoveSpeed = 480.0f;

	void ConfigureForKind();
	void PlayClip(UAnimSequence* Seq, bool bLoop, float PlayRate = 1.0f);
	void EnterState(EAIState NewState);
	void AutoAlignMeshForward();
	void SetBreathActive(bool bActive);
	void TryDamagePlayer(AActor* PlayerActor, float Dmg, float PostDmg, float RangeCheck, bool bAllowDodgeIFrames = true);
	float SampleTerrainZ(const FVector& XY) const;

	UFUNCTION()
	void HandleCreatureDied(AActor* DeadActor);
};
