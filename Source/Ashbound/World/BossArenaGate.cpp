#include "World/BossArenaGate.h"
#include "World/AshboundWorldSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ProstheticComponent.h"
#include "AI/AshboundBossCharacter.h"
#include "AI/CombatAIComponent.h"
#include "Combat/PostureComponent.h"
#include "AshboundCharacter.h"
#include "AshboundPlayerController.h"
#include "Combat/AshboundCameraShake.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

ABossArenaGate::ABossArenaGate()
{
	PrimaryActorTick.bCanEverTick = false;

	FogBlocker = CreateDefaultSubobject<UBoxComponent>(TEXT("FogBlocker"));
	FogBlocker->SetBoxExtent(FVector(25.0f, 320.0f, 220.0f));
	FogBlocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FogBlocker->SetCollisionResponseToAllChannels(ECR_Block);
	RootComponent = FogBlocker;

	// Place trigger strictly inside the boss arena (+X side: [160..400]) so player's 42cm capsule clears FogBlocker ([-25..+25]) before sealing.
	EntryTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("EntryTrigger"));
	EntryTrigger->SetupAttachment(RootComponent);
	EntryTrigger->SetRelativeLocation(FVector(280.0f, 0.0f, 0.0f));
	EntryTrigger->SetBoxExtent(FVector(120.0f, 340.0f, 220.0f));
	EntryTrigger->SetCollisionProfileName(TEXT("Trigger"));

	// Fog wall spans the full gateway aperture (Y: [-280..+280], Z: [0..520] up to Torii lintel).
	FogWallMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FogWallMesh"));
	FogWallMesh->SetupAttachment(RootComponent);
	FogWallMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FogWallMesh->SetCastShadow(false);
	FogWallMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 80.0f));
	FogWallMesh->SetRelativeScale3D(FVector(0.10f, 5.8f, 5.4f));
	FogWallMesh->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMeshFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMeshFinder.Succeeded())
	{
		FogWallMesh->SetStaticMesh(CubeMeshFinder.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FogMatFinder(TEXT("/Game/Ashbound/Materials/M_BossFogWall.M_BossFogWall"));
	if (FogMatFinder.Succeeded())
	{
		FogWallMesh->SetMaterial(0, FogMatFinder.Object);
	}
}

void ABossArenaGate::BeginPlay()
{
	Super::BeginPlay();

	bEncounterActive = false;
	FogBlocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (FogWallMesh)
	{
		FogWallMesh->SetVisibility(false);
	}

	EntryTrigger->OnComponentBeginOverlap.AddDynamic(this, &ABossArenaGate::OnEntryBeginOverlap);
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		Reg->RegisterArenaGate(this);
	}
	SetLinkedBoss(LinkedBoss);
}

void ABossArenaGate::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		Reg->UnregisterArenaGate(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ABossArenaGate::SetLinkedBoss(AAshboundBossCharacter* NewBoss)
{
	if (LinkedBoss == NewBoss)
	{
		if (LinkedBoss && LinkedBoss->GetPostureComponent())
		{
			LinkedBoss->GetPostureComponent()->OnActorDied.AddUniqueDynamic(this, &ABossArenaGate::HandleBossDied);
		}
		return;
	}
	if (LinkedBoss && LinkedBoss->GetPostureComponent())
	{
		LinkedBoss->GetPostureComponent()->OnActorDied.RemoveDynamic(this, &ABossArenaGate::HandleBossDied);
	}
	bEncounterActive = false;
	FogBlocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (FogWallMesh)
	{
		FogWallMesh->SetVisibility(false);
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
	AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(OtherActor);
	if (bEncounterActive || !PlayerChar || !PlayerChar->IsPlayerControlled())
	{
		return;
	}
	if (LinkedBoss && LinkedBoss->GetPostureComponent() && LinkedBoss->GetPostureComponent()->IsAlive())
	{
		UCombatAIComponent* BossAI = LinkedBoss->GetCombatAIComponent();
		if (!BossAI)
		{
			return;
		}
		bEncounterActive = true;
		FogBlocker->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		if (FogWallMesh)
		{
			FogWallMesh->SetVisibility(true);
		}
		// Dramatic fog-wall walk-through stride + subtle FOV pull & rumble as the gate seals behind you!
		PlayerChar->TriggerFogGateWalkThrough(0.95f);
		if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(PlayerChar->GetController()))
		{
			PC->ClientStartCameraShake(UAshboundWallClankCameraShake::StaticClass(), 0.75f);
			if (PC->TryPlayBossIntroCutscene(LinkedBoss))
			{
				// BossAI activation + music kick in automatically when Act III finishes or skips!
				return;
			}
			BossAI->ActivateEncounter(PlayerChar);
			PC->StartBossMusic();
		}
		else
		{
			BossAI->ActivateEncounter(PlayerChar);
		}
	}
}

void ABossArenaGate::HandleBossDied(AActor* DeadBoss)
{
	if (!DeadBoss || DeadBoss != LinkedBoss || !bEncounterActive)
	{
		return;
	}
	bEncounterActive = false;
	FogBlocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (FogWallMesh)
	{
		FogWallMesh->SetVisibility(false);
	}
	if (GetWorld())
	{
		if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetWorld()->GetFirstPlayerController()))
		{
			// Refill player flasks & spirit emblems directly from encounter logic (never from HUD!).
			if (AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(PC->GetPawn()))
			{
				if (UPostureComponent* PlayerPosture = PlayerChar->GetPostureComponent())
				{
					PlayerPosture->RestoreAll();
				}
				if (UProstheticComponent* Prosthetic = PlayerChar->FindComponentByClass<UProstheticComponent>())
				{
					Prosthetic->RestoreEmblems();
				}
			}
			PC->StopBossMusic();
			PC->MarkBossDefeatedAndSave();
		}
	}
}

void ABossArenaGate::ResetCombatActor_Implementation()
{
	bEncounterActive = false;
	FogBlocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (FogWallMesh)
	{
		FogWallMesh->SetVisibility(false);
	}
	if (GetWorld())
	{
		if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetWorld()->GetFirstPlayerController()))
		{
			PC->StopBossMusic();
		}
	}
}
