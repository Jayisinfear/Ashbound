#include "AI/CombatAIComponent.h"
#include "AI/AshboundEnemy.h"
#include "AI/AshboundBossCharacter.h"
#include "World/AshboundWorldSubsystem.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/AshboundGameplayTags.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "UObject/ObjectKey.h"
#include "Ashbound.h"

namespace
{
	struct FCombatAIRuntimeState
	{
		bool bReturningHome = false;
		bool bIsPhase2OpenerQueue = false;
		double PendingQueueExpireTime = 0.0;
	};

	TMap<FObjectKey, FCombatAIRuntimeState>& GetAIRuntimeStates()
	{
		static TMap<FObjectKey, FCombatAIRuntimeState> States;
		return States;
	}
}

UCombatAIComponent::UCombatAIComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCombatAIComponent::BeginPlay()
{
	Super::BeginPlay();

	TMap<FObjectKey, FCombatAIRuntimeState>& RuntimeStates = GetAIRuntimeStates();
	for (auto It = RuntimeStates.CreateIterator(); It; ++It)
	{
		if (!It.Key().ResolveObjectPtr())
		{
			It.RemoveCurrent();
		}
	}

	if (AActor* Owner = GetOwner())
	{
		CombatStateComp = Owner->FindComponentByClass<UCombatStateComponent>();
		PostureComp = Owner->FindComponentByClass<UPostureComponent>();
	}

	if (!MoveDataTable)
	{
		const bool bOwnerIsBoss = (Cast<AAshboundBossCharacter>(GetOwner()) != nullptr);
		const FString PreferredCsv = bOwnerIsBoss ? TEXT("DT_BossMoves_Sevarog.csv") : TEXT("DT_EnemyMoves_Kwang.csv");
		MoveDataTable = AshboundData::LoadCsvTable(this, FBossMoveRow::StaticStruct(), PreferredCsv);
		if (!MoveDataTable)
		{
			MoveDataTable = AshboundData::LoadCsvTable(this, FBossMoveRow::StaticStruct(), TEXT("DT_BossMoves.csv"));
		}
	}

	if (bIsFeelGauntletDummy && AggroRange > 900.0f)
	{
		AggroRange = 680.0f;
	}
	const bool bOwnerIsBoss = (Cast<AAshboundBossCharacter>(GetOwner()) != nullptr);
	if (!bIsFeelGauntletDummy && !bOwnerIsBoss && CombatStyle == ECombatAIStyle::Auto && GetOwner())
	{
		// Stable per placed actor, so a formation keeps its archetype between launches.
		static constexpr ECombatAIStyle AutoStyles[] = {
			ECombatAIStyle::Duelist,
			ECombatAIStyle::Aggressor,
			ECombatAIStyle::Sentinel
		};
		const uint32 StyleHash = GetTypeHash(GetOwner()->GetName());
		CombatStyle = AutoStyles[StyleHash % UE_ARRAY_COUNT(AutoStyles)];
	}
	if (!bIsFeelGauntletDummy && !bOwnerIsBoss)
	{
		switch (CombatStyle)
		{
		case ECombatAIStyle::Aggressor:
			PreferredCombatDist = FMath::Min(PreferredCombatDist, 175.0f);
			DecisionIntervalSec = FMath::Clamp(DecisionIntervalSec * 0.78f, 0.26f, 0.48f);
			DeflectReactionChance = 0.34f;
			BlockReactionChance = 0.24f;
			break;
		case ECombatAIStyle::Sentinel:
			PreferredCombatDist = FMath::Max(PreferredCombatDist, 250.0f);
			DecisionIntervalSec = FMath::Clamp(DecisionIntervalSec * 1.18f, 0.42f, 0.72f);
			DeflectReactionChance = 0.60f;
			BlockReactionChance = 0.28f;
			break;
		case ECombatAIStyle::Duelist:
			PreferredCombatDist = FMath::Clamp(PreferredCombatDist, 190.0f, 225.0f);
			DeflectReactionChance = 0.52f;
			BlockReactionChance = 0.24f;
			break;
		default:
			break;
		}
	}
	else if (!bIsFeelGauntletDummy && bOwnerIsBoss && CombatStyle != ECombatAIStyle::Auto)
	{
		// Arena Sevarog stays Auto so balanced combat tests remain unchanged; world guardians gain distinct archetypes.
		switch (CombatStyle)
		{
		case ECombatAIStyle::Duelist:
			PreferredCombatDist = FMath::Clamp(PreferredCombatDist, 170.0f, 195.0f);
			DecisionIntervalSec = FMath::Clamp(DecisionIntervalSec * 0.80f, 0.22f, 0.30f);
			DeflectReactionChance = 0.65f;
			BlockReactionChance = 0.20f;
			break;
		case ECombatAIStyle::Aggressor:
			PreferredCombatDist = FMath::Min(PreferredCombatDist, 165.0f);
			DecisionIntervalSec = FMath::Clamp(DecisionIntervalSec * 0.76f, 0.20f, 0.28f);
			DeflectReactionChance = 0.42f;
			BlockReactionChance = 0.22f;
			break;
		case ECombatAIStyle::Sentinel:
			PreferredCombatDist = FMath::Max(PreferredCombatDist, 250.0f);
			DecisionIntervalSec = FMath::Clamp(DecisionIntervalSec * 1.24f, 0.40f, 0.52f);
			DeflectReactionChance = 0.68f;
			BlockReactionChance = 0.30f;
			break;
		default:
			break;
		}
	}
	BaseDecisionIntervalSec = DecisionIntervalSec;
	bEncounterActivated = !bAwaitEncounterActivation;
	RngStream.Initialize(RandomSeed);

	if (CombatStateComp)
	{
		CombatStateComp->OnCombatHitResolved.AddUniqueDynamic(this, &UCombatAIComponent::HandleOwnHitResolved);
	}
}

void UCombatAIComponent::HandleOwnHitResolved(EResolveHitOutcome Outcome, AActor* Attacker, FVector HitLocation)
{
	if (bCinematicPaused || !CombatStateComp || !PostureComp || !PostureComp->IsAlive())
	{
		return;
	}
	if (Outcome == EResolveHitOutcome::Deflected && Attacker && !CombatStateComp->HasTag(AshboundTags::Status_PostureBroken))
	{
		// Signature Sekiro duel cadence: after deflecting player, drop guard and fire a fast riposte.
		TargetPlayer = Attacker;
		CombatStateComp->SetCurrentTarget(Attacker);
		CombatStateComp->StopGuard();
		AIGuardReleaseTime = 0.0;
		bPendingCounterRiposte = true;
		if (GetWorld())
		{
			NextDecisionTime = GetWorld()->GetTimeSeconds() + 0.14;
		}
	}
}

void UCombatAIComponent::ActivateEncounter(AActor* TargetActor)
{
	if (!TargetActor)
	{
		return;
	}
	const UPostureComponent* TargetPosture = TargetActor->FindComponentByClass<UPostureComponent>();
	if (!TargetPosture || !TargetPosture->IsAlive())
	{
		return;
	}

	const bool bWasActivated = bEncounterActivated;
	bEncounterActivated = true;
	TargetPlayer = TargetActor;
	if (CombatStateComp)
	{
		CombatStateComp->SetCurrentTarget(TargetActor);
		if (!bWasActivated && Cast<AAshboundBossCharacter>(GetOwner()) && CombatStateComp->FeedbackData && CombatStateComp->FeedbackData->BossRoarSFX && GetWorld())
		{
			UGameplayStatics::PlaySoundAtLocation(
				GetWorld(),
				CombatStateComp->FeedbackData->BossRoarSFX,
				GetOwner()->GetActorLocation(),
				0.38f * CombatStateComp->SFXVolumeScale,
				0.96f,
				0.0f,
				CombatStateComp->FeedbackData->CombatAttenuation.Get());
		}
	}
}

void UCombatAIComponent::QueuePhase2TransitionOpener()
{
	PendingComboQueue.Empty();
	if (const AAshboundBossCharacter* Boss = Cast<AAshboundBossCharacter>(GetOwner()))
	{
		switch (Boss->GetBossRigType())
		{
		case EAshboundBossRigType::Kwang:
			PendingComboQueue.Add(TEXT("Boss_KW_AirSlam"));
			PendingComboQueue.Add(TEXT("Boss_KW_LightningR"));
			break;
		case EAshboundBossRigType::Greystone:
			PendingComboQueue.Add(TEXT("Boss_GS_Whirlwind"));
			PendingComboQueue.Add(TEXT("Boss_GS_Hammer_Charge"));
			break;
		default:
			PendingComboQueue.Add(TEXT("Boss_AerialSlam"));
			PendingComboQueue.Add(TEXT("Boss_RollCatch_Cleaver"));
			break;
		}
	}
	else
	{
		PendingComboQueue.Add(TEXT("Boss_AerialSlam"));
		PendingComboQueue.Add(TEXT("Boss_RollCatch_Cleaver"));
	}
	RemainingComboFollowups = PendingComboQueue.Num();
	FCombatAIRuntimeState& RuntimeState = GetAIRuntimeStates().FindOrAdd(FObjectKey(this));
	RuntimeState.bIsPhase2OpenerQueue = (PendingComboQueue.Num() > 0);
	RuntimeState.PendingQueueExpireTime = 0.0;
	if (GetWorld())
	{
		NextDecisionTime = GetWorld()->GetTimeSeconds() + 0.55;
	}
}

void UCombatAIComponent::ResetAI()
{
	CurrentPhase = 1;
	bEncounterActivated = !bAwaitEncounterActivation;
	bPendingCounterRiposte = false;
	bWasAttackingLastTick = false;
	LastStartedAttackId = NAME_None;
	RemainingComboFollowups = 0;
	PendingComboQueue.Empty();
	LastDummyMoveIndex = -1;
	DecisionIntervalSec = BaseDecisionIntervalSec;
	NextDecisionTime = 0.0;
	AIGuardReleaseTime = 0.0;
	NextOrbitFlipTime = 0.0;
	OrbitSign = 1.0f;
	MoveCooldownReadyTimes.Empty();
	GetAIRuntimeStates().Remove(FObjectKey(this));
	RngStream.Initialize(RandomSeed);
	TargetPlayer.Reset();

	if (CombatStateComp)
	{
		CombatStateComp->StopGuard();
		CombatStateComp->SetCurrentTarget(nullptr);
	}

	if (const APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		if (AAIController* AIC = Cast<AAIController>(OwnerPawn->GetController()))
		{
			AIC->StopMovement();
		}
	}
}

void UCombatAIComponent::AcquireTarget()
{
	AActor* Owner = GetOwner();
	if (!GetWorld() || !Owner)
	{
		return;
	}
	if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
	{
		const UPostureComponent* PlayerPosture = PlayerPawn->FindComponentByClass<UPostureComponent>();
		const float Dist = FVector::Dist(PlayerPawn->GetActorLocation(), Owner->GetActorLocation());
		if (PlayerPosture && PlayerPosture->IsAlive() && Dist <= AggroRange)
		{
			if (!bEncounterActivated)
			{
				const AAshboundBossCharacter* BossOwner = Cast<AAshboundBossCharacter>(Owner);
				if (BossOwner && BossOwner->bUseArenaStoryEffects)
				{
					// Boss waits cleanly inside arena until Fog Gate triggers or player is well inside (> +80cm).
					if (PlayerPawn->GetActorLocation().X <= 80.0f)
					{
						return;
					}
				}
				bEncounterActivated = true;
			}
			if (TargetPlayer.Get() != PlayerPawn)
			{
				NextOrbitFlipTime = 0.0;
				OrbitSign = 1.0f;
			}
			TargetPlayer = PlayerPawn;
			if (CombatStateComp)
			{
				CombatStateComp->SetCurrentTarget(PlayerPawn);
			}
			return;
		}
	}
	TargetPlayer.Reset();
	if (CombatStateComp)
	{
		CombatStateComp->SetCurrentTarget(nullptr);
	}
}

void UCombatAIComponent::OnIncomingDanger(AActor* DangerSource, EPerilousType PerilousType)
{
	if (bCinematicPaused || !CombatStateComp || !PostureComp || !PostureComp->IsAlive() || !GetOwner())
	{
		return;
	}
	if (CombatStateComp->HasTag(AshboundTags::Status_PostureBroken))
	{
		return;
	}

	const float Roll = RngStream.FRand();
	const float ClampedDeflect = FMath::Clamp(DeflectReactionChance, 0.0f, 1.0f);
	const float ClampedBlock = FMath::Clamp(BlockReactionChance, 0.0f, 1.0f - ClampedDeflect);

	if (PerilousType == EPerilousType::Sweep)
	{
		// Unblockable sweep: drop guard and dodge back out of range.
		AIGuardReleaseTime = 0.0;
		CombatStateComp->StopGuard();
		if (Roll <= ClampedDeflect && DangerSource)
		{
			FVector AwayDir = (GetOwner()->GetActorLocation() - DangerSource->GetActorLocation()).GetSafeNormal2D();
			if (AwayDir.IsNearlyZero())
			{
				AwayDir = -GetOwner()->GetActorForwardVector().GetSafeNormal2D();
			}
			CombatStateComp->TryStartDodge(AwayDir);
		}
		return;
	}

	if (!CombatStateComp->bEnableSekiroDeflect)
	{
		// Pure Elden Ring mode: bosses & enemies never Sekiro-deflect player attacks; they rely on poise & spacing.
		return;
	}

	// Deflect reaction opens a fresh guard press right before contact; block opens a slightly earlier guard.
	if (Roll <= ClampedDeflect || Roll <= (ClampedDeflect + ClampedBlock))
	{
		if (CombatStateComp->TryStartGuard())
		{
			const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
			AIGuardReleaseTime = Now + ((Roll <= ClampedDeflect) ? 0.16 : 0.45);
		}
	}
}

void UCombatAIComponent::SetCinematicPaused(bool bPaused)
{
	if (bCinematicPaused == bPaused)
	{
		return;
	}
	bCinematicPaused = bPaused;
	if (bPaused)
	{
		bPendingCounterRiposte = false;
		AIGuardReleaseTime = 0.0;
		if (CombatStateComp)
		{
			CombatStateComp->StopGuard();
			CombatStateComp->InterruptCurrentAction();
		}
		if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
		{
			if (AAIController* AIC = Cast<AAIController>(OwnerPawn->GetController()))
			{
				AIC->StopMovement();
			}
			if (UPawnMovementComponent* Movement = OwnerPawn->GetMovementComponent())
			{
				Movement->StopMovementImmediately();
			}
		}
	}
}

void UCombatAIComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bCinematicPaused || !CombatStateComp || !PostureComp || !PostureComp->IsAlive() || !GetOwner())
	{
		return;
	}

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (AIGuardReleaseTime > 0.0 && Now >= AIGuardReleaseTime)
	{
		AIGuardReleaseTime = 0.0;
		CombatStateComp->StopGuard();
	}

	if (CombatStateComp->HasTag(AshboundTags::Status_PostureBroken) || CombatStateComp->HasTag(AshboundTags::Status_HitStun))
	{
		if (const APawn* OwnerPawn = Cast<APawn>(GetOwner()))
		{
			if (AAIController* AIC = Cast<AAIController>(OwnerPawn->GetController()))
			{
				AIC->StopMovement();
			}
		}
		return;
	}

	if (AAshboundEnemy* OwnerEnemy = Cast<AAshboundEnemy>(GetOwner());
		OwnerEnemy && OwnerEnemy->bWorldEnemy && OwnerEnemy->PatrolLeashRadius > 0.0f)
	{
		FCombatAIRuntimeState& RuntimeState = GetAIRuntimeStates().FindOrAdd(FObjectKey(this));
		const FVector HomeLoc = OwnerEnemy->GetHomeLocation();
		const float DistFromHome = FVector::Dist(OwnerEnemy->GetActorLocation(), HomeLoc);
		if (!RuntimeState.bReturningHome && DistFromHome > OwnerEnemy->PatrolLeashRadius)
		{
			RuntimeState.bReturningHome = true;
			RuntimeState.bIsPhase2OpenerQueue = false;
			RuntimeState.PendingQueueExpireTime = 0.0;
			TargetPlayer.Reset();
			CombatStateComp->SetCurrentTarget(nullptr);
			PendingComboQueue.Empty();
			RemainingComboFollowups = 0;
			bPendingCounterRiposte = false;
			CombatStateComp->StopGuard();
			CombatStateComp->InterruptCurrentAction();
		}
		if (RuntimeState.bReturningHome)
		{
			const float ReturnResetDistance = FMath::Min(220.0f, OwnerEnemy->PatrolLeashRadius);
			if (DistFromHome <= ReturnResetDistance)
			{
				if (AAIController* AIC = Cast<AAIController>(OwnerEnemy->GetController()))
				{
					AIC->StopMovement();
				}
				CombatStateComp->StopGuard();
				CombatStateComp->ResetToIdle();
				ResetAI();
			}
			else
			{
				bool bNavMoving = false;
				if (AAIController* AIC = Cast<AAIController>(OwnerEnemy->GetController()))
				{
					if (AIC->GetMoveStatus() != EPathFollowingStatus::Moving)
					{
						const EPathFollowingRequestResult::Type Req = AIC->MoveToLocation(HomeLoc, 100.0f);
						bNavMoving = (Req == EPathFollowingRequestResult::RequestSuccessful);
					}
					else
					{
						bNavMoving = true;
					}
				}
				if (!bNavMoving)
				{
					const FVector DirHome = (HomeLoc - OwnerEnemy->GetActorLocation()).GetSafeNormal2D();
					if (!DirHome.IsNearlyZero())
					{
						OwnerEnemy->AddMovementInput(DirHome, 1.0f);
					}
				}
			}
			return;
		}
	}

	if (TargetPlayer.IsValid())
	{
		const UPostureComponent* PlayerPosture = TargetPlayer->FindComponentByClass<UPostureComponent>();
		const float DistToTarget = FVector::Dist(TargetPlayer->GetActorLocation(), GetOwner()->GetActorLocation());
		if (!PlayerPosture || !PlayerPosture->IsAlive() || DistToTarget > AggroRange * 1.25f)
		{
			const bool bPlayerDied = (!PlayerPosture || !PlayerPosture->IsAlive());
			TargetPlayer.Reset();
			CombatStateComp->SetCurrentTarget(nullptr);
			if (bPlayerDied)
			{
				PendingComboQueue.Empty();
				RemainingComboFollowups = 0;
				CombatStateComp->StopGuard();
				CombatStateComp->InterruptCurrentAction();
				if (const APawn* OwnerPawn = Cast<APawn>(GetOwner()))
				{
					if (AAIController* AIC = Cast<AAIController>(OwnerPawn->GetController()))
					{
						AIC->StopMovement();
					}
				}
			}
		}
	}

	if (!TargetPlayer.IsValid())
	{
		CombatStateComp->SetCurrentTarget(nullptr);
		AcquireTarget();
		if (!TargetPlayer.IsValid())
		{
			return;
		}
	}

	// Always face target when not mid-committed attack.
	if (!CombatStateComp->IsAttackCommitted())
	{
		FVector ToPlayer = TargetPlayer->GetActorLocation() - GetOwner()->GetActorLocation();
		ToPlayer.Z = 0.0f;
		if (!ToPlayer.IsNearlyZero())
		{
			GetOwner()->SetActorRotation(FMath::RInterpTo(GetOwner()->GetActorRotation(), ToPlayer.Rotation(), DeltaTime, 8.0f));
		}
	}

	UpdateMovementAndAttacks(Now);
}

void UCombatAIComponent::UpdateMovementAndAttacks(double Now)
{
	if (!TargetPlayer.IsValid() || !CombatStateComp)
	{
		return;
	}
	const bool bIsAttackingNow = CombatStateComp->HasTag(AshboundTags::Action_Attacking);
	if (bWasAttackingLastTick && !bIsAttackingNow && (PendingComboQueue.Num() > 0 || RemainingComboFollowups > 0) && !bIsFeelGauntletDummy)
	{
		NextDecisionTime = Now + 0.08;
	}
	bWasAttackingLastTick = bIsAttackingNow;

	if (bIsAttackingNow || CombatStateComp->HasTag(AshboundTags::Action_Guarding))
	{
		return;
	}

	const float Dist = FVector::Dist(GetOwner()->GetActorLocation(), TargetPlayer->GetActorLocation());
	if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		AAIController* AIC = Cast<AAIController>(OwnerPawn->GetController());
		if (Dist > PreferredCombatDist)
		{
			bool bNavMoving = false;
			if (AIC)
			{
				if (AIC->GetMoveStatus() != EPathFollowingStatus::Moving)
				{
					const EPathFollowingRequestResult::Type Req = AIC->MoveToActor(TargetPlayer.Get(), PreferredCombatDist * 0.85f);
					bNavMoving = (Req == EPathFollowingRequestResult::RequestSuccessful);
				}
				else
				{
					bNavMoving = true;
				}
			}
			// Fallback direct pursuit if NavMesh is missing or still building.
			if (!bNavMoving)
			{
				const FVector DirToTarget = (TargetPlayer->GetActorLocation() - OwnerPawn->GetActorLocation()).GetSafeNormal2D();
				if (!DirToTarget.IsNearlyZero())
				{
					OwnerPawn->AddMovementInput(DirToTarget, 1.0f);
				}
			}
		}
		else if (AIC && AIC->GetMoveStatus() == EPathFollowingStatus::Moving)
		{
			AIC->StopMovement();
		}
		// Elden Ring stalking cadence: only circle the player inside combat band (never fight pursuit!).
		if (Dist <= PreferredCombatDist && Dist >= 120.0f && Now < NextDecisionTime)
		{
			if (Now >= NextOrbitFlipTime)
			{
				OrbitSign = (RngStream.FRand() < 0.5f) ? -1.0f : 1.0f;
				NextOrbitFlipTime = Now + static_cast<double>(RngStream.FRandRange(2.4f, 4.2f));
			}
			const FVector ToTarget = (TargetPlayer->GetActorLocation() - OwnerPawn->GetActorLocation()).GetSafeNormal2D();
			if (!ToTarget.IsNearlyZero())
			{
				const FVector StrafeDir = FVector::CrossProduct(FVector::UpVector, ToTarget) * OrbitSign;
				OwnerPawn->AddMovementInput(StrafeDir, bIsFeelGauntletDummy ? 0.42f : 0.48f);
			}
		}
		// Allied spacing (anti-bunching): flank using cached world registry instead of scanning actors per tick!
		if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
		{
			TArray<AAshboundEnemy*> Allies;
			Reg->GetRegisteredEnemies(Allies);
			FVector Separation = FVector::ZeroVector;
			const FVector MyLoc = OwnerPawn->GetActorLocation();
			for (AAshboundEnemy* Ally : Allies)
			{
				if (!Ally || Ally == OwnerPawn) continue;
				const UPostureComponent* AllyPosture = Ally->GetPostureComponent();
				if (!AllyPosture || !AllyPosture->IsAlive()) continue;
				const FVector Diff = MyLoc - Ally->GetActorLocation();
				const float D2 = Diff.Size2D();
				if (D2 > 1.0f && D2 < 260.0f && FMath::Abs(Diff.Z) < 180.0f)
				{
					Separation += FVector(Diff.X, Diff.Y, 0.0f).GetSafeNormal() * ((260.0f - D2) / 260.0f);
				}
			}
			if (!Separation.IsNearlyZero())
			{
				OwnerPawn->AddMovementInput(Separation.GetSafeNormal(), 0.65f);
			}
		}
		// Smarter retreat-circle beat when player is actively swinging close by (reward aggressive spacing & punish timing!)
		if (bIsFeelGauntletDummy && Dist < 195.0f && Now < NextDecisionTime)
		{
			if (const UCombatStateComponent* PlayerState = TargetPlayer->FindComponentByClass<UCombatStateComponent>();
				PlayerState && PlayerState->HasTag(AshboundTags::Action_Attacking))
			{
				const FVector Away = (OwnerPawn->GetActorLocation() - TargetPlayer->GetActorLocation()).GetSafeNormal2D();
				if (!Away.IsNearlyZero())
				{
					OwnerPawn->AddMovementInput(Away, 0.45f);
				}
			}
		}
	}

	if (Now < NextDecisionTime)
	{
		return;
	}

	if (bPendingCounterRiposte)
	{
		bPendingCounterRiposte = false;
		if (Dist <= 250.0f)
		{
			FName RiposteId = TEXT("Boss_Combo_2");
			AAshboundBossCharacter* BossOwner = Cast<AAshboundBossCharacter>(GetOwner());
			if (bIsFeelGauntletDummy)
			{
				RiposteId = TEXT("Enemy_Slash_2");
			}
			else if (BossOwner)
			{
				if (BossOwner->GetBossRigType() == EAshboundBossRigType::Kwang) { RiposteId = TEXT("Boss_KW_Slash_2"); }
				else if (BossOwner->GetBossRigType() == EAshboundBossRigType::Greystone) { RiposteId = TEXT("Boss_GS_Hammer_Light2"); }
			}
			if (CombatStateComp->TryStartAttackById(RiposteId))
			{
				if (BossOwner) { BossOwner->NotifyBossAttackStarted(RiposteId); }
				LastStartedAttackId = RiposteId;
				NextDecisionTime = Now + static_cast<double>(bIsFeelGauntletDummy ? 0.90f : DecisionIntervalSec);
				return;
			}
		}
	}

	NextDecisionTime = Now + static_cast<double>(bIsFeelGauntletDummy ? RngStream.FRandRange(0.95f, 1.45f) : DecisionIntervalSec);

	bool bPlayerGuarding = false;
	if (const UCombatStateComponent* PlayerState = TargetPlayer->FindComponentByClass<UCombatStateComponent>())
	{
		bPlayerGuarding = PlayerState->HasTag(AshboundTags::Action_Guarding);
	}

	if (bIsFeelGauntletDummy)
	{
		if (Dist <= 225.0f)
		{
			static const FName DummyMoves[] = {
				TEXT("Enemy_Slash_1"),
				TEXT("Enemy_Slash_2")
			};
			const int32 NextIdx = (LastDummyMoveIndex + 1) % UE_ARRAY_COUNT(DummyMoves);
			if (CombatStateComp->TryStartAttackById(DummyMoves[NextIdx]))
			{
				LastDummyMoveIndex = NextIdx;
			}
		}
		return;
	}

	// Boss chained follow-up combos driven by explicit combo queue (supports multi-timing Elden Ring strings).
	if (PendingComboQueue.Num() > 0)
	{
		const FName FollowupId = PendingComboQueue[0];
		const FBossMoveRow* FollowupRow = nullptr;
		if (MoveDataTable && MoveDataTable->GetRowStruct() == FBossMoveRow::StaticStruct())
		{
			for (const TPair<FName, uint8*>& Pair : MoveDataTable->GetRowMap())
			{
				const FBossMoveRow* Row = reinterpret_cast<const FBossMoveRow*>(Pair.Value);
				if (Row && Row->AttackId == FollowupId)
				{
					FollowupRow = Row;
					break;
				}
			}
		}

		// If the queued follow-up also exists as a DT_BossMoves row, validate it and enforce phase, range & cooldown;
		// combo-only link moves (e.g. Boss_FastFlurry_2) use the close-range chain band (<= 310cm).
		const bool bRowValid = !FollowupRow || (
			FMath::IsFinite(FollowupRow->CooldownSec) && FollowupRow->CooldownSec >= 0.0f &&
			FMath::IsFinite(FollowupRow->MinRange) && FMath::IsFinite(FollowupRow->MaxRange) &&
			FollowupRow->MinRange <= FollowupRow->MaxRange &&
			FollowupRow->MinPhase <= FollowupRow->MaxPhase);
		const bool bPhaseOk = !FollowupRow || (CurrentPhase >= FollowupRow->MinPhase && CurrentPhase <= FollowupRow->MaxPhase);
		const bool bRangeOk = FollowupRow ? (Dist >= FollowupRow->MinRange && Dist <= FMath::Max(FollowupRow->MaxRange, 310.0f)) : (Dist <= 310.0f);
		const double* ReadyTime = MoveCooldownReadyTimes.Find(FollowupId);
		const bool bCooldownReady = (!ReadyTime || Now >= *ReadyTime);
		if (!bRowValid || !bPhaseOk)
		{
			PendingComboQueue.Empty();
			RemainingComboFollowups = 0;
			if (FCombatAIRuntimeState* RuntimeState = GetAIRuntimeStates().Find(FObjectKey(this)))
			{
				RuntimeState->bIsPhase2OpenerQueue = false;
				RuntimeState->PendingQueueExpireTime = 0.0;
			}
			return;
		}
		if (!bRangeOk)
		{
			FCombatAIRuntimeState& RuntimeState = GetAIRuntimeStates().FindOrAdd(FObjectKey(this));
			const bool bChaseOpener = RuntimeState.bIsPhase2OpenerQueue ||
				FollowupId == TEXT("Boss_KW_AirSlam") ||
				FollowupId == TEXT("Boss_GS_SprintSlash") ||
				FollowupId == TEXT("Boss_GS_Hammer_Charge") ||
				FollowupId == TEXT("Boss_AerialSlam") ||
				FollowupId == TEXT("Boss_RollCatch_Cleaver");
			if (bChaseOpener)
			{
				if (RuntimeState.PendingQueueExpireTime <= 0.0)
				{
					RuntimeState.PendingQueueExpireTime = Now + 3.0;
				}
				if (Now < RuntimeState.PendingQueueExpireTime)
				{
					const float MaxAllowedDist = FollowupRow ? FMath::Max(FollowupRow->MaxRange, 310.0f) : 310.0f;
					if (APawn* OwnerPawn = Cast<APawn>(GetOwner()); OwnerPawn && TargetPlayer.IsValid() && Dist > MaxAllowedDist)
					{
						bool bNavMoving = false;
						if (AAIController* AIC = Cast<AAIController>(OwnerPawn->GetController()))
						{
							if (AIC->GetMoveStatus() != EPathFollowingStatus::Moving)
							{
								const EPathFollowingRequestResult::Type Req = AIC->MoveToActor(TargetPlayer.Get(), FMath::Max(80.0f, MaxAllowedDist * 0.75f));
								bNavMoving = (Req == EPathFollowingRequestResult::RequestSuccessful);
							}
							else
							{
								bNavMoving = true;
							}
						}
						if (!bNavMoving)
						{
							const FVector DirToTarget = (TargetPlayer->GetActorLocation() - OwnerPawn->GetActorLocation()).GetSafeNormal2D();
							if (!DirToTarget.IsNearlyZero())
							{
								OwnerPawn->AddMovementInput(DirToTarget, 1.0f);
							}
						}
					}
					NextDecisionTime = Now + 0.12;
					return;
				}
			}
			PendingComboQueue.Empty();
			RemainingComboFollowups = 0;
			RuntimeState.bIsPhase2OpenerQueue = false;
			RuntimeState.PendingQueueExpireTime = 0.0;
			return;
		}
		if (!bCooldownReady)
		{
			NextDecisionTime = *ReadyTime;
			return; // Keep queued follow-up / Phase 2 opener and retry right as cooldown expires.
		}
		if (CombatStateComp->TryStartAttackById(FollowupId))
		{
			if (AAshboundBossCharacter* BossOwner = Cast<AAshboundBossCharacter>(GetOwner()))
			{
				BossOwner->NotifyBossAttackStarted(FollowupId);
			}
			if (FollowupRow && FollowupRow->bIsDelayedFeint)
			{
				CombatStateComp->TriggerDelayedFeintHold(0.14f, CurrentPhase >= 2 ? 0.36f : 0.44f);
			}
			PendingComboQueue.RemoveAt(0);
			RemainingComboFollowups = PendingComboQueue.Num();
			if (FCombatAIRuntimeState* RuntimeState = GetAIRuntimeStates().Find(FObjectKey(this)))
			{
				RuntimeState->PendingQueueExpireTime = 0.0;
				if (PendingComboQueue.Num() == 0)
				{
					RuntimeState->bIsPhase2OpenerQueue = false;
				}
			}
			LastStartedAttackId = FollowupId;
			if (FollowupRow)
			{
				MoveCooldownReadyTimes.Add(FollowupId, Now + static_cast<double>(FollowupRow->CooldownSec));
			}
			NextDecisionTime = Now + static_cast<double>(DecisionIntervalSec);
		}
		else
		{
			// Drop an unplayable/missing follow-up cleanly so the AI never retries it indefinitely.
			PendingComboQueue.Empty();
			RemainingComboFollowups = 0;
			if (FCombatAIRuntimeState* RuntimeState = GetAIRuntimeStates().Find(FObjectKey(this)))
			{
				RuntimeState->bIsPhase2OpenerQueue = false;
				RuntimeState->PendingQueueExpireTime = 0.0;
			}
			NextDecisionTime = Now + static_cast<double>(DecisionIntervalSec);
		}
		return;
	}

	if (const FBossMoveRow* Chosen = PickWeightedMove(Dist, bPlayerGuarding, Now))
	{
		if (CombatStateComp->TryStartAttackById(Chosen->AttackId))
		{
			if (AAshboundBossCharacter* BossOwner = Cast<AAshboundBossCharacter>(GetOwner()))
			{
				BossOwner->NotifyBossAttackStarted(Chosen->AttackId);
			}
			if (Chosen->bIsDelayedFeint)
			{
				CombatStateComp->TriggerDelayedFeintHold(0.14f, CurrentPhase >= 2 ? 0.36f : 0.44f);
			}
			LastStartedAttackId = Chosen->AttackId;
			MoveCooldownReadyTimes.Add(Chosen->AttackId, Now + static_cast<double>(Chosen->CooldownSec));
			PendingComboQueue.Empty();
			if (Chosen->AttackId == TEXT("Enemy_Slash_1"))
			{
				const float FollowupChance = CombatStyle == ECombatAIStyle::Aggressor ? 0.68f
					: (CombatStyle == ECombatAIStyle::Duelist ? 0.40f : 0.18f);
				if (RngStream.FRand() <= FollowupChance)
				{
					PendingComboQueue.Add(TEXT("Enemy_Slash_2"));
				}
			}
			else if (Chosen->AttackId == TEXT("Boss_KW_Slash_1"))
			{
				PendingComboQueue.Add(TEXT("Boss_KW_Slash_2"));
				if (CurrentPhase >= 2)
				{
					PendingComboQueue.Add(TEXT("Boss_KW_ComboC"));
					if (RngStream.FRand() < 0.70f)
					{
						PendingComboQueue.Add(RngStream.FRand() < 0.55f ? TEXT("Boss_KW_ComboD") : TEXT("Boss_KW_HeavyRMB"));
					}
				}
				else if (RngStream.FRand() < 0.65f)
				{
					PendingComboQueue.Add(TEXT("Boss_KW_ComboC"));
				}
			}
			else if (Chosen->AttackId == TEXT("Boss_KW_ComboC"))
			{
				PendingComboQueue.Add(TEXT("Boss_KW_ComboD"));
				if (CurrentPhase >= 2 && RngStream.FRand() < 0.65f)
				{
					PendingComboQueue.Add(TEXT("Boss_KW_LightningR"));
				}
			}
			else if (Chosen->AttackId == TEXT("Boss_KW_ThrowQ") && CurrentPhase >= 2 && RngStream.FRand() < 0.70f)
			{
				PendingComboQueue.Add(TEXT("Boss_KW_AirSlam"));
			}
			else if (Chosen->AttackId == TEXT("Boss_KW_AirSlam") && CurrentPhase >= 2 && RngStream.FRand() < 0.75f)
			{
				PendingComboQueue.Add(TEXT("Boss_KW_Slash_2"));
			}
			else if (Chosen->AttackId == TEXT("Boss_GS_Hammer_Light1"))
			{
				PendingComboQueue.Add(TEXT("Boss_GS_Hammer_Light2"));
				if (CurrentPhase >= 2)
				{
					if (RngStream.FRand() < 0.85f)
					{
						PendingComboQueue.Add(RngStream.FRand() < 0.55f ? TEXT("Boss_GS_Hammer_Heavy") : TEXT("Boss_GS_Whirlwind"));
					}
				}
				else if (RngStream.FRand() < 0.55f)
				{
					PendingComboQueue.Add(TEXT("Boss_GS_Hammer_Heavy"));
				}
			}
			else if (Chosen->AttackId == TEXT("Boss_GS_SprintSlash"))
			{
				if (CurrentPhase >= 2 && RngStream.FRand() < 0.85f)
				{
					PendingComboQueue.Add(TEXT("Boss_GS_Hammer_Charge"));
				}
				else if (RngStream.FRand() < 0.60f)
				{
					PendingComboQueue.Add(TEXT("Boss_GS_HeavyAttack"));
				}
			}
			else if (Chosen->AttackId == TEXT("Boss_GS_Hammer_Heavy") && CurrentPhase >= 2 && RngStream.FRand() < 0.70f)
			{
				PendingComboQueue.Add(RngStream.FRand() < 0.50f ? TEXT("Boss_GS_Axe_Heavy") : TEXT("Boss_GS_ChargedThrust"));
			}
			else if (Chosen->AttackId == TEXT("Boss_GS_Whirlwind") && CurrentPhase >= 2 && RngStream.FRand() < 0.65f)
			{
				PendingComboQueue.Add(TEXT("Boss_GS_Hammer_Charge"));
			}
			else if (Chosen->AttackId == TEXT("Boss_Combo_1"))
			{
				float ChainChance = (CurrentPhase >= 2) ? 0.85f : 0.60f;
				if (CombatStyle == ECombatAIStyle::Aggressor)
				{
					ChainChance = (CurrentPhase >= 2) ? 0.95f : 0.82f;
				}
				else if (CombatStyle == ECombatAIStyle::Duelist)
				{
					ChainChance = (CurrentPhase >= 2) ? 0.92f : 0.75f;
				}
				else if (CombatStyle == ECombatAIStyle::Sentinel)
				{
					ChainChance = (CurrentPhase >= 2) ? 0.78f : 0.52f;
				}
				if (RngStream.FRand() <= ChainChance)
				{
					PendingComboQueue.Add(TEXT("Boss_Combo_2"));
					if (CurrentPhase >= 2)
					{
						const float FinisherRoll = RngStream.FRand();
						if (CombatStyle == ECombatAIStyle::Aggressor)
						{
							PendingComboQueue.Add(FinisherRoll < 0.50f ? TEXT("Boss_RollCatch_Cleaver") : TEXT("Boss_HeavyOverhead"));
						}
						else if (CombatStyle == ECombatAIStyle::Duelist)
						{
							PendingComboQueue.Add(FinisherRoll < 0.55f ? TEXT("Boss_PerilousThrust") : TEXT("Boss_PerilousSweep"));
						}
						else if (CombatStyle == ECombatAIStyle::Sentinel)
						{
							PendingComboQueue.Add(FinisherRoll < 0.45f ? TEXT("Boss_DelayedStrike") : (FinisherRoll < 0.80f ? TEXT("Boss_PerilousSweep") : TEXT("Boss_RollCatch_Cleaver")));
						}
						else if (FinisherRoll < 0.35f)
						{
							PendingComboQueue.Add(TEXT("Boss_RollCatch_Cleaver"));
						}
						else if (FinisherRoll < 0.68f)
						{
							PendingComboQueue.Add(TEXT("Boss_PerilousSweep"));
						}
						else
						{
							PendingComboQueue.Add(TEXT("Boss_HeavyOverhead"));
						}
					}
					else if (CombatStyle == ECombatAIStyle::Aggressor)
					{
						if (RngStream.FRand() < 0.58f)
						{
							PendingComboQueue.Add(TEXT("Boss_HeavyOverhead"));
						}
					}
					else if (CombatStyle == ECombatAIStyle::Sentinel)
					{
						if (RngStream.FRand() < 0.48f)
						{
							PendingComboQueue.Add(TEXT("Boss_DelayedStrike"));
						}
					}
					else if (RngStream.FRand() < 0.35f)
					{
						PendingComboQueue.Add(TEXT("Boss_HeavyOverhead"));
					}
				}
			}
			else if (Chosen->AttackId == TEXT("Boss_FastFlurry_1"))
			{
				PendingComboQueue.Add(TEXT("Boss_FastFlurry_2"));
				const float ThirdFlurryChance = (CombatStyle == ECombatAIStyle::Duelist) ? 0.90f
					: (CombatStyle == ECombatAIStyle::Aggressor ? 0.72f : 0.45f);
				if (CurrentPhase >= 2 || RngStream.FRand() < ThirdFlurryChance)
				{
					PendingComboQueue.Add(TEXT("Boss_FastFlurry_3"));
				}
				const float ThrustFinisherChance = (CombatStyle == ECombatAIStyle::Duelist) ? 0.68f : 0.45f;
				if (CurrentPhase >= 2 && RngStream.FRand() < ThrustFinisherChance)
				{
					PendingComboQueue.Add(TEXT("Boss_PerilousThrust"));
				}
			}
			else if (Chosen->AttackId == TEXT("Boss_AerialSlam") && CurrentPhase >= 2)
			{
				const float SlamFollowChance = (CombatStyle == ECombatAIStyle::Aggressor) ? 0.85f
					: (CombatStyle == ECombatAIStyle::Sentinel ? 0.40f : 0.65f);
				if (RngStream.FRand() < SlamFollowChance)
				{
					PendingComboQueue.Add(CombatStyle == ECombatAIStyle::Aggressor ? TEXT("Boss_RollCatch_Cleaver") : TEXT("Boss_FastFlurry_2"));
				}
			}
			RemainingComboFollowups = PendingComboQueue.Num();
		}
	}
}

const FBossMoveRow* UCombatAIComponent::PickWeightedMove(float DistanceToTarget, bool bPlayerGuarding, double Now)
{
	if (!MoveDataTable || MoveDataTable->GetRowStruct() != FBossMoveRow::StaticStruct())
	{
		return nullptr;
	}

	TArray<const FBossMoveRow*> Candidates;
	TArray<double> CandidateWeights;
	double TotalWeight = 0.0;

	const bool bOwnerIsBoss = (Cast<AAshboundBossCharacter>(GetOwner()) != nullptr);
	for (const TPair<FName, uint8*>& Pair : MoveDataTable->GetRowMap())
	{
		const FBossMoveRow* Row = reinterpret_cast<const FBossMoveRow*>(Pair.Value);
		if (!Row || Row->AttackId.IsNone())
		{
			continue;
		}
		// Prevent cross-skeleton invisible attacks symmetrically: Boss skips Enemy_*, Enemy skips Boss_*!
		const FString AttackIdStr = Row->AttackId.ToString();
		if ((bOwnerIsBoss && AttackIdStr.StartsWith(TEXT("Enemy_"))) ||
			(!bOwnerIsBoss && AttackIdStr.StartsWith(TEXT("Boss_"))))
		{
			continue;
		}
		if (!FMath::IsFinite(Row->Weight) || Row->Weight <= 0.0f ||
			!FMath::IsFinite(Row->CooldownSec) || Row->CooldownSec < 0.0f ||
			!FMath::IsFinite(Row->MinRange) || !FMath::IsFinite(Row->MaxRange) ||
			Row->MinRange > Row->MaxRange || Row->MinPhase > Row->MaxPhase)
		{
			continue;
		}
		if (CurrentPhase < Row->MinPhase || CurrentPhase > Row->MaxPhase)
		{
			continue;
		}
		if (DistanceToTarget < Row->MinRange || DistanceToTarget > Row->MaxRange)
		{
			continue;
		}
		if (Row->bRequiresPlayerGuarding && !bPlayerGuarding)
		{
			continue;
		}
		if (const double* ReadyTime = MoveCooldownReadyTimes.Find(Row->AttackId))
		{
			if (Now < *ReadyTime)
			{
				continue;
			}
		}
		double StyleMultiplier = 1.0;
		if (!bOwnerIsBoss)
		{
			const bool bFirstSlash = Row->AttackId == TEXT("Enemy_Slash_1");
			const bool bSecondSlash = Row->AttackId == TEXT("Enemy_Slash_2");
			if (CombatStyle == ECombatAIStyle::Aggressor)
			{
				StyleMultiplier = bSecondSlash ? 1.35 : (bFirstSlash ? 0.78 : 1.0);
			}
			else if (CombatStyle == ECombatAIStyle::Sentinel)
			{
				StyleMultiplier = bFirstSlash ? 1.32 : (bSecondSlash ? 0.82 : 1.0);
			}
			else if (CombatStyle == ECombatAIStyle::Duelist)
			{
				StyleMultiplier = bSecondSlash ? 1.08 : 1.0;
			}
		}
		else if (CombatStyle != ECombatAIStyle::Auto)
		{
			const FName Id = Row->AttackId;
			if (CombatStyle == ECombatAIStyle::Duelist)
			{
				// Vael / Grove: fast flurries, swift combos, agile gap-closers; fewer heavy delays.
				if (Id == TEXT("Boss_FastFlurry_1") || Id == TEXT("Boss_FastFlurry_3")) { StyleMultiplier = 1.85; }
				else if (Id == TEXT("Boss_Combo_1") || Id == TEXT("Boss_Combo_2")) { StyleMultiplier = 1.35; }
				else if (Id == TEXT("Boss_PerilousThrust")) { StyleMultiplier = 1.30; }
				else if (Id == TEXT("Boss_AerialSlam")) { StyleMultiplier = 1.15; }
				else if (Id == TEXT("Boss_DelayedStrike")) { StyleMultiplier = 0.55; }
				else if (Id == TEXT("Boss_HeavyOverhead") || Id == TEXT("Boss_RollCatch_Cleaver")) { StyleMultiplier = 0.68; }
			}
			else if (CombatStyle == ECombatAIStyle::Aggressor)
			{
				// Orun / Foundry: relentless slams, heavy overheads, roll-catch cleavers.
				if (Id == TEXT("Boss_AerialSlam")) { StyleMultiplier = 1.85; }
				else if (Id == TEXT("Boss_HeavyOverhead")) { StyleMultiplier = 1.75; }
				else if (Id == TEXT("Boss_RollCatch_Cleaver")) { StyleMultiplier = 1.70; }
				else if (Id == TEXT("Boss_Combo_1")) { StyleMultiplier = 1.30; }
				else if (Id == TEXT("Boss_DelayedStrike")) { StyleMultiplier = 0.72; }
			}
			else if (CombatStyle == ECombatAIStyle::Sentinel)
			{
				// Ithren / Citadel: commanding patience, delayed feints, perilous sweeps & thrusts.
				if (Id == TEXT("Boss_DelayedStrike")) { StyleMultiplier = 1.85; }
				else if (Id == TEXT("Boss_PerilousSweep")) { StyleMultiplier = 1.80; }
				else if (Id == TEXT("Boss_PerilousThrust")) { StyleMultiplier = 1.75; }
				else if (Id == TEXT("Boss_RollCatch_Cleaver")) { StyleMultiplier = 1.45; }
				else if (Id == TEXT("Boss_FastFlurry_1") || Id == TEXT("Boss_FastFlurry_3")) { StyleMultiplier = 0.50; }
			}
		}
		const double EffectiveWeight = static_cast<double>(Row->Weight) * StyleMultiplier;
		Candidates.Add(Row);
		CandidateWeights.Add(EffectiveWeight);
		TotalWeight += EffectiveWeight;
	}

	if (Candidates.Num() == 0 || !FMath::IsFinite(TotalWeight) || TotalWeight <= 0.0)
	{
		return nullptr;
	}

	double Pick = static_cast<double>(RngStream.FRand()) * TotalWeight;
	for (int32 CandidateIndex = 0; CandidateIndex < Candidates.Num(); ++CandidateIndex)
	{
		Pick -= CandidateWeights[CandidateIndex];
		if (Pick < 0.0)
		{
			return Candidates[CandidateIndex];
		}
	}
	return Candidates.Last();
}
