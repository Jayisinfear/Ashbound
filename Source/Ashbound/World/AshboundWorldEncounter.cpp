#include "World/AshboundWorldEncounter.h"
#include "World/AshboundGuardianVisual.h"
#include "World/AshboundRelicTypes.h"
#include "AI/AshboundBossCharacter.h"
#include "AI/CombatAIComponent.h"
#include "AshboundCharacter.h"
#include "AshboundPlayerController.h"
#include "Combat/PostureComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
	EAshboundRelic ResolveGuardianRelic(FName GuardianId)
	{
		if (GuardianId == TEXT("GroveGuardian")) { return EAshboundRelic::RootSeed; }
		if (GuardianId == TEXT("FoundryGuardian")) { return EAshboundRelic::EmberSeal; }
		if (GuardianId == TEXT("CitadelGuardian")) { return EAshboundRelic::HollowLens; }
		return EAshboundRelic::None;
	}

	const TCHAR* GetRelicDisplayName(EAshboundRelic Relic)
	{
		switch (Relic)
		{
		case EAshboundRelic::RootSeed: return TEXT("Root Seed");
		case EAshboundRelic::EmberSeal: return TEXT("Ember Seal");
		case EAshboundRelic::HollowLens: return TEXT("Hollow Lens");
		default: return TEXT("Relic");
		}
	}
}

AAshboundWorldEncounter::AAshboundWorldEncounter()
{
	PrimaryActorTick.bCanEverTick = false;
	Entry = CreateDefaultSubobject<USphereComponent>(TEXT("Entry"));
	SetRootComponent(Entry);
	Entry->InitSphereRadius(1900.0f);
	Entry->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Entry->SetCollisionObjectType(ECC_WorldDynamic);
	Entry->SetCollisionResponseToAllChannels(ECR_Ignore);
	Entry->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
}

void AAshboundWorldEncounter::BeginPlay()
{
	Super::BeginPlay();
	Entry->OnComponentBeginOverlap.AddUniqueDynamic(this, &AAshboundWorldEncounter::OnEntry);
	if (LinkedGuardian && LinkedGuardian->GetPostureComponent())
	{
		LinkedGuardian->GetPostureComponent()->OnActorDied.AddUniqueDynamic(this, &AAshboundWorldEncounter::OnGuardianDied);
	}
	// The controller loads its save during BeginPlay, whose actor order is unspecified.
	// Defer Paragon skin loading until RestoreProgress() confirms this guardian is still alive.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimerForNextTick(this, &AAshboundWorldEncounter::RestoreProgress);
	}
}

void AAshboundWorldEncounter::EnsureGuardianVisualInitialized()
{
	if (bVisualInitialized || bClaimed || !LinkedGuardian || !IsValid(LinkedGuardian))
	{
		return;
	}
	bVisualInitialized = true;
	UAshboundGuardianVisual* Visual = LinkedGuardian->FindComponentByClass<UAshboundGuardianVisual>();
	if (!Visual)
	{
		Visual = NewObject<UAshboundGuardianVisual>(LinkedGuardian);
		LinkedGuardian->AddInstanceComponent(Visual);
		Visual->RegisterComponent();
	}
	Visual->InitializeVisual(GuardianId);
}

void AAshboundWorldEncounter::RestoreProgress()
{
	if (bClaimed || bProgressRestored)
	{
		return;
	}
	UWorld* World = GetWorld();
	AAshboundPlayerController* PC = World ? Cast<AAshboundPlayerController>(World->GetFirstPlayerController()) : nullptr;
	if (!PC)
	{
		if (World)
		{
			World->GetTimerManager().SetTimerForNextTick(this, &AAshboundWorldEncounter::RestoreProgress);
		}
		return;
	}
	bProgressRestored = true;
	if (PC->HasDefeatedWorldGuardian(GuardianId))
	{
		bClaimed = true;
		if (Entry) { Entry->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
		if (IsValid(LinkedGuardian)) { LinkedGuardian->Destroy(); }
		return;
	}
	EnsureGuardianVisualInitialized();
}

void AAshboundWorldEncounter::OnEntry(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	AAshboundCharacter* Player = Cast<AAshboundCharacter>(Other);
	if (!Player || !Player->IsPlayerControlled() || !LinkedGuardian) { return; }
	if (!bProgressRestored)
	{
		RestoreProgress();
		if (!bProgressRestored) { return; }
	}
	if (bClaimed || !IsValid(LinkedGuardian)) { return; }
	EnsureGuardianVisualInitialized();
	if (UCombatAIComponent* AI = LinkedGuardian->GetCombatAIComponent())
	{
		if (AI->HasEncounterStarted() || !LinkedGuardian->GetPostureComponent() || !LinkedGuardian->GetPostureComponent()->IsAlive()) { return; }
		if (UAshboundGuardianVisual* Visual = LinkedGuardian->FindComponentByClass<UAshboundGuardianVisual>())
		{
			Visual->PlayAwaken();
		}
		if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(Player->GetController()))
		{
			bool bCutsceneStarted = false;
			if (!bIntroCutscenePlayed && !PC->HasPlayedGuardianIntro(GuardianId) && ResolveGuardianRelic(GuardianId) != EAshboundRelic::None)
			{
				bCutsceneStarted = PC->TryPlayGuardianIntroCutscene(LinkedGuardian, GuardianId);
				if (bCutsceneStarted)
				{
					bIntroCutscenePlayed = true;
				}
			}
			if (!bCutsceneStarted)
			{
				AI->ActivateEncounter(Player);
				PC->StartBossMusic();
				PC->ShowWorldNotice(LinkedGuardian->BossDisplayName, FText::FromString(TEXT("Guardian encounter")));
			}
		}
		else
		{
			AI->ActivateEncounter(Player);
		}
	}
}

void AAshboundWorldEncounter::RetryGuardianVictory()
{
	if (!IsValid(LinkedGuardian))
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(VictoryRetryTimer);
		}
		bVictoryPending = false;
		return;
	}
	OnGuardianDied(LinkedGuardian);
}

void AAshboundWorldEncounter::OnGuardianDied(AActor* Dead)
{
	if (bClaimed || Dead != LinkedGuardian || GuardianId.IsNone()) { return; }
	AAshboundPlayerController* PC = GetWorld() ? Cast<AAshboundPlayerController>(GetWorld()->GetFirstPlayerController()) : nullptr;
	if (!PC)
	{
		if (!bVictoryPending)
		{
			bVictoryPending = true;
			UE_LOG(LogTemp, Warning, TEXT("WorldEncounter %s deferring victory reward: missing AshboundPlayerController."), *GuardianId.ToString());
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().SetTimer(VictoryRetryTimer, this, &AAshboundWorldEncounter::RetryGuardianVictory, 0.25f, true);
			}
		}
		return;
	}
	if (bVictoryPending)
	{
		bVictoryPending = false;
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(VictoryRetryTimer);
		}
	}
	bClaimed = true;
	LinkedGuardian->bWorldGuardianDefeated = true;
	Entry->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (AAshboundCharacter* Player = Cast<AAshboundCharacter>(PC->GetPawn())) { Player->AddAshRunes(BonusAsh); }
	PC->StopBossMusic();
	PC->UnlockWorldRelic(GuardianId);
	PC->MarkWorldGuardianDefeated(GuardianId);
	const EAshboundRelic Relic = ResolveGuardianRelic(GuardianId);
	if (Relic != EAshboundRelic::None)
	{
		PC->ShowWorldNotice(LinkedGuardian->BossDisplayName, FText::FromString(FString::Printf(
			TEXT("%s unlocked in Relics. %d bonus Ash recovered."), GetRelicDisplayName(Relic), BonusAsh)));
	}
	else if (GuardianId == TEXT("CrossroadsWarden"))
	{
		PC->ShowWorldNotice(LinkedGuardian->BossDisplayName, FText::FromString(FString::Printf(
			TEXT("Gate reaver felled. %d bonus Ash recovered."), BonusAsh)));
	}
	else if (GuardianId == TEXT("MossrootBlade"))
	{
		PC->ShowWorldNotice(LinkedGuardian->BossDisplayName, FText::FromString(FString::Printf(
			TEXT("Mossroot champion felled. %d bonus Ash recovered."), BonusAsh)));
	}
	else if (GuardianId == TEXT("CitadelKnight"))
	{
		PC->ShowWorldNotice(LinkedGuardian->BossDisplayName, FText::FromString(FString::Printf(
			TEXT("Citadel knight felled. %d bonus Ash recovered."), BonusAsh)));
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("WorldEncounter has unmapped GuardianId '%s'; skipping bogus relic notice."), *GuardianId.ToString());
		PC->ShowWorldNotice(LinkedGuardian->BossDisplayName, FText::FromString(FString::Printf(
			TEXT("Guardian felled. %d bonus Ash recovered."), BonusAsh)));
	}
}
