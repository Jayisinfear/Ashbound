#include "World/BossArenaGate.h"
#include "Components/BoxComponent.h"
#include "AI/AshboundBossCharacter.h"
#include "Combat/PostureComponent.h"
#include "AshboundCharacter.h"

ABossArenaGate::ABossArenaGate()
{
	PrimaryActorTick.bCanEverTick = false;

	EntryTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("EntryTrigger"));
	EntryTrigger->SetBoxExtent(FVector(100.0f, 300.0f, 200.0f));
	EntryTrigger->SetCollisionProfileName(TEXT("Trigger"));
	RootComponent = EntryTrigger;

	FogBlocker = CreateDefaultSubobject<UBoxComponent>(TEXT("FogBlocker"));
	FogBlocker->SetupAttachment(RootComponent);
	FogBlocker->SetBoxExtent(FVector(30.0f, 300.0f, 220.0f));
	FogBlocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FogBlocker->SetCollisionResponseToAllChannels(ECR_Block);
}

void ABossArenaGate::BeginPlay()
{
	Super::BeginPlay();

	EntryTrigger->OnComponentBeginOverlap.AddDynamic(this, &ABossArenaGate::OnEntryBeginOverlap);
	SetLinkedBoss(LinkedBoss);
}

void ABossArenaGate::SetLinkedBoss(AAshboundBossCharacter* NewBoss)
{
	if (LinkedBoss && LinkedBoss->GetPostureComponent())
	{
		LinkedBoss->GetPostureComponent()->OnActorDied.RemoveDynamic(this, &ABossArenaGate::HandleBossDied);
	}

	LinkedBoss = NewBoss;

	if (LinkedBoss && LinkedBoss->GetPostureComponent())
	{
		LinkedBoss->GetPostureComponent()->OnActorDied.AddUniqueDynamic(this, &ABossArenaGate::HandleBossDied);
	}
}

void ABossArenaGate::OnEntryBeginOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (bEncounterActive || !Cast<AAshboundCharacter>(OtherActor))
	{
		return;
	}
	if (LinkedBoss && LinkedBoss->GetPostureComponent() && LinkedBoss->GetPostureComponent()->IsAlive())
	{
		bEncounterActive = true;
		FogBlocker->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
}

void ABossArenaGate::HandleBossDied(AActor* DeadBoss)
{
	bEncounterActive = false;
	FogBlocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ABossArenaGate::ResetCombatActor_Implementation()
{
	bEncounterActive = false;
	FogBlocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
