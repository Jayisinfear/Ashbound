#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/AshboundCombatInterfaces.h"
#include "BossArenaGate.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class AAshboundBossCharacter;

/**
 * Fog-gate encounter trigger that seals the boss arena on entry and resets cleanly on Idol rest.
 */
UCLASS()
class ASHBOUND_API ABossArenaGate : public AActor, public IResettableCombatActor
{
	GENERATED_BODY()

public:
	ABossArenaGate();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void ResetCombatActor_Implementation() override;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "BossArena")
	TObjectPtr<AAshboundBossCharacter> LinkedBoss;

	UFUNCTION(BlueprintCallable, Category = "BossArena")
	void SetLinkedBoss(AAshboundBossCharacter* NewBoss);

	UFUNCTION(BlueprintPure, Category = "BossArena")
	bool IsEncounterActive() const { return bEncounterActive; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UBoxComponent> FogBlocker;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UBoxComponent> EntryTrigger;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> FogWallMesh;

	bool bEncounterActive = false;

	UFUNCTION()
	void OnEntryBeginOverlap(
		UPrimitiveComponent* OverlappedComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void HandleBossDied(AActor* DeadBoss);
};
