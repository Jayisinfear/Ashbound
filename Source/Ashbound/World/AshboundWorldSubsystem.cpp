#include "World/AshboundWorldSubsystem.h"
#include "AI/AshboundEnemy.h"
#include "World/SculptorsIdol.h"
#include "World/GrapplePoint.h"
#include "World/BossArenaGate.h"
#include "Engine/World.h"

UAshboundWorldSubsystem* UAshboundWorldSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	if (UWorld* World = WorldContext->GetWorld())
	{
		return World->GetSubsystem<UAshboundWorldSubsystem>();
	}
	return nullptr;
}

void UAshboundWorldSubsystem::RegisterEnemy(AAshboundEnemy* Enemy)
{
	if (IsValid(Enemy) && Enemy->GetWorld() == GetWorld())
	{
		Enemies.AddUnique(Enemy);
	}
}

void UAshboundWorldSubsystem::UnregisterEnemy(AAshboundEnemy* Enemy)
{
	if (Enemy)
	{
		Enemies.RemoveSingleSwap(Enemy);
	}
}

void UAshboundWorldSubsystem::RegisterIdol(ASculptorsIdol* Idol)
{
	if (IsValid(Idol) && Idol->GetWorld() == GetWorld())
	{
		Idols.AddUnique(Idol);
	}
}

void UAshboundWorldSubsystem::UnregisterIdol(ASculptorsIdol* Idol)
{
	if (Idol)
	{
		Idols.RemoveSingleSwap(Idol);
	}
}

void UAshboundWorldSubsystem::RegisterGrapplePoint(AGrapplePoint* Point)
{
	if (IsValid(Point) && Point->GetWorld() == GetWorld())
	{
		GrapplePoints.AddUnique(Point);
	}
}

void UAshboundWorldSubsystem::UnregisterGrapplePoint(AGrapplePoint* Point)
{
	if (Point)
	{
		GrapplePoints.RemoveSingleSwap(Point);
	}
}

void UAshboundWorldSubsystem::RegisterArenaGate(ABossArenaGate* Gate)
{
	if (!IsValid(Gate) || Gate->GetWorld() != GetWorld())
	{
		return;
	}
	if (!ArenaGate.IsValid() || ArenaGate.Get() == Gate)
	{
		ArenaGate = Gate;
	}
}

void UAshboundWorldSubsystem::UnregisterArenaGate(ABossArenaGate* Gate)
{
	if (ArenaGate.Get() == Gate)
	{
		ArenaGate.Reset();
	}
}

void UAshboundWorldSubsystem::GetRegisteredEnemies(TArray<AAshboundEnemy*>& OutEnemies) const
{
	OutEnemies.Reset();
	for (const TWeakObjectPtr<AAshboundEnemy>& WeakE : Enemies)
	{
		if (AAshboundEnemy* E = WeakE.Get(); IsValid(E))
		{
			OutEnemies.Add(E);
		}
	}
}

void UAshboundWorldSubsystem::GetRegisteredIdols(TArray<ASculptorsIdol*>& OutIdols) const
{
	OutIdols.Reset();
	for (const TWeakObjectPtr<ASculptorsIdol>& WeakI : Idols)
	{
		if (ASculptorsIdol* I = WeakI.Get(); IsValid(I))
		{
			OutIdols.Add(I);
		}
	}
}

void UAshboundWorldSubsystem::GetRegisteredGrapplePoints(TArray<AGrapplePoint*>& OutPoints) const
{
	OutPoints.Reset();
	for (const TWeakObjectPtr<AGrapplePoint>& WeakG : GrapplePoints)
	{
		if (AGrapplePoint* G = WeakG.Get(); IsValid(G))
		{
			OutPoints.Add(G);
		}
	}
}

ABossArenaGate* UAshboundWorldSubsystem::GetArenaGate() const
{
	return ArenaGate.Get();
}
