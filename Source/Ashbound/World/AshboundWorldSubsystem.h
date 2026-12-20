#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AshboundWorldSubsystem.generated.h"

class AAshboundEnemy;
class ASculptorsIdol;
class AGrapplePoint;
class ABossArenaGate;

/**
 * Lightweight per-world actor registry eliminating per-tick GetAllActorsOfClass scans
 * for melee separation, AI ally flanking, lock-on targeting, Deathblow sweeps, Idols, and Grapple Points.
 */
UCLASS()
class ASHBOUND_API UAshboundWorldSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void RegisterEnemy(AAshboundEnemy* Enemy);
	void UnregisterEnemy(AAshboundEnemy* Enemy);

	void RegisterIdol(ASculptorsIdol* Idol);
	void UnregisterIdol(ASculptorsIdol* Idol);

	void RegisterGrapplePoint(AGrapplePoint* Point);
	void UnregisterGrapplePoint(AGrapplePoint* Point);

	void RegisterArenaGate(ABossArenaGate* Gate);
	void UnregisterArenaGate(ABossArenaGate* Gate);

	void GetRegisteredEnemies(TArray<AAshboundEnemy*>& OutEnemies) const;
	void GetRegisteredIdols(TArray<ASculptorsIdol*>& OutIdols) const;
	void GetRegisteredGrapplePoints(TArray<AGrapplePoint*>& OutPoints) const;
	ABossArenaGate* GetArenaGate() const;

	static UAshboundWorldSubsystem* Get(const UObject* WorldContext);

private:
	TArray<TWeakObjectPtr<AAshboundEnemy>> Enemies;
	TArray<TWeakObjectPtr<ASculptorsIdol>> Idols;
	TArray<TWeakObjectPtr<AGrapplePoint>> GrapplePoints;
	TWeakObjectPtr<ABossArenaGate> ArenaGate;
};
