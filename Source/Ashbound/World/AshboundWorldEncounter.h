#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshboundWorldEncounter.generated.h"

class USphereComponent;
class AAshboundBossCharacter;

/** Activates a guardian locally and records its reward once per journey. */
UCLASS()
class ASHBOUND_API AAshboundWorldEncounter : public AActor
{
	GENERATED_BODY()
public:
	AAshboundWorldEncounter();
	virtual void BeginPlay() override;

	UPROPERTY(EditInstanceOnly, Category="Encounter")
	TObjectPtr<AAshboundBossCharacter> LinkedGuardian;
	UPROPERTY(EditInstanceOnly, Category="Encounter")
	FName GuardianId;
	UPROPERTY(EditInstanceOnly, Category="Encounter", meta=(ClampMin="0"))
	int32 BonusAsh = 0;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> Entry;
	bool bClaimed = false;
	bool bProgressRestored = false;
	bool bVisualInitialized = false;
	bool bIntroCutscenePlayed = false;
	bool bVictoryPending = false;
	FTimerHandle VictoryRetryTimer;
	void RestoreProgress();
	void EnsureGuardianVisualInitialized();
	void RetryGuardianVictory();
	UFUNCTION()
	void OnEntry(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent,
		int32 BodyIndex, bool bFromSweep, const FHitResult& Hit);
	UFUNCTION()
	void OnGuardianDied(AActor* Dead);
};
