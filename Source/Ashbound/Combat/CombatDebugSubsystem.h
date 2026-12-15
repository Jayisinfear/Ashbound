#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Combat/AshboundCombatTypes.h"
#include "CombatDebugSubsystem.generated.h"

/**
 * Debug telemetry subsystem toggled via CVar `ashbound.DebugCombat 1`.
 */
UCLASS()
class ASHBOUND_API UCombatDebugSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static bool IsDebugEnabled();

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableInEditor() const override { return false; }

	void RecordResolutionEvent(
		const AActor* Attacker,
		const AActor* Defender,
		EResolveHitOutcome Outcome,
		double GuardDeltaSec);

private:
	FString LastResolutionSummary;
	double LastResolutionTime = -10.0;
};
