#include "World/SculptorsIdol.h"
#include "Components/SphereComponent.h"
#include "AshboundCharacter.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Combat/AshboundCombatInterfaces.h"
#include "Components/ProstheticComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

ASculptorsIdol::ASculptorsIdol()
{
	PrimaryActorTick.bCanEverTick = false;

	TriggerSphere = CreateDefaultSubobject<USphereComponent>(TEXT("TriggerSphere"));
	TriggerSphere->InitSphereRadius(InteractionRadius);
	TriggerSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	RootComponent = TriggerSphere;
}

void ASculptorsIdol::RestAtIdol(AAshboundCharacter* PlayerChar)
{
	if (PlayerChar)
	{
		if (UCombatStateComponent* StateComp = PlayerChar->GetCombatStateComponent())
		{
			StateComp->ResetToIdle();
		}
		if (UProstheticComponent* Prosthetic = PlayerChar->FindComponentByClass<UProstheticComponent>())
		{
			Prosthetic->RestoreEmblems();
		}
	}

	if (!GetWorld())
	{
		return;
	}

	TArray<AActor*> Resettables;
	UGameplayStatics::GetAllActorsWithInterface(GetWorld(), UResettableCombatActor::StaticClass(), Resettables);
	for (AActor* Actor : Resettables)
	{
		if (Actor && Actor != PlayerChar)
		{
			IResettableCombatActor::Execute_ResetCombatActor(Actor);
		}
	}
}
