#include "AI/CombatAIComponent.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/AshboundGameplayTags.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Ashbound.h"

UCombatAIComponent::UCombatAIComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCombatAIComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		CombatStateComp = Owner->FindComponentByClass<UCombatStateComponent>();
		PostureComp = Owner->FindComponentByClass<UPostureComponent>();
	}

	if (!MoveDataTable)
	{
		MoveDataTable = AshboundData::LoadCsvTable(this, FBossMoveRow::StaticStruct(), TEXT("DT_BossMoves.csv"));
	}

	BaseDecisionIntervalSec = DecisionIntervalSec;
	bEncounterActivated = !bAwaitEncounterActivation;
	RngStream.Initialize(RandomSeed);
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

	bEncounterActivated = true;
	TargetPlayer = TargetActor;
	if (CombatStateComp)
	{
		CombatStateComp->SetCurrentTarget(TargetActor);
	}
}

void UCombatAIComponent::ResetAI()
{
	CurrentPhase = 1;
	bEncounterActivated = !bAwaitEncounterActivation;
	LastDummyMoveIndex = -1;
	DecisionIntervalSec = BaseDecisionIntervalSec;
	NextDecisionTime = 0.0;
	AIGuardReleaseTime = 0.0;
	MoveCooldownReadyTimes.Empty();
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
				// Boss waits cleanly inside arena until Fog Gate triggers or player is well inside (> +80cm).
				if (PlayerPawn->GetActorLocation().X <= 80.0f)
				{
					return;
				}
				bEncounterActivated = true;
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
	if (!CombatStateComp || !PostureComp || !PostureComp->IsAlive() || !GetOwner())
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

void UCombatAIComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!CombatStateComp || !PostureComp || !PostureComp->IsAlive() || !GetOwner())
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
	if (CombatStateComp->HasTag(AshboundTags::Action_Attacking) || CombatStateComp->HasTag(AshboundTags::Action_Guarding))
	{
		return;
	}

	const float Dist = FVector::Dist(GetOwner()->GetActorLocation(), TargetPlayer->GetActorLocation());
	if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		if (AAIController* AIC = Cast<AAIController>(OwnerPawn->GetController()))
		{
			if (Dist > PreferredCombatDist)
			{
				if (AIC->GetMoveStatus() != EPathFollowingStatus::Moving)
				{
					AIC->MoveToActor(TargetPlayer.Get(), PreferredCombatDist * 0.75f);
				}
			}
			else if (AIC->GetMoveStatus() == EPathFollowingStatus::Moving)
			{
				AIC->StopMovement();
			}
		}
	}

	if (Now < NextDecisionTime)
	{
		return;
	}

	NextDecisionTime = Now + static_cast<double>(bIsFeelGauntletDummy ? RngStream.FRandRange(0.95f, 1.45f) : DecisionIntervalSec);

	bool bPlayerGuarding = false;
	if (const UCombatStateComponent* PlayerState = TargetPlayer->FindComponentByClass<UCombatStateComponent>())
	{
		bPlayerGuarding = PlayerState->HasTag(AshboundTags::Action_Guarding);
	}

	if (bIsFeelGauntletDummy)
	{
		if (Dist <= 280.0f)
		{
			static const FName DummyMoves[] = {
				TEXT("Enemy_Slash_1"),
				TEXT("Enemy_Slash_2"),
				TEXT("Boss_Combo_1"),
				TEXT("Boss_Combo_2")
			};
			const int32 NextIdx = (LastDummyMoveIndex + 1) % UE_ARRAY_COUNT(DummyMoves);
			if (CombatStateComp->TryStartAttackById(DummyMoves[NextIdx]))
			{
				LastDummyMoveIndex = NextIdx;
			}
		}
		return;
	}

	if (const FBossMoveRow* Chosen = PickWeightedMove(Dist, bPlayerGuarding, Now))
	{
		if (CombatStateComp->TryStartAttackById(Chosen->AttackId))
		{
			MoveCooldownReadyTimes.Add(Chosen->AttackId, Now + static_cast<double>(Chosen->CooldownSec));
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
	double TotalWeight = 0.0;

	for (const TPair<FName, uint8*>& Pair : MoveDataTable->GetRowMap())
	{
		const FBossMoveRow* Row = reinterpret_cast<const FBossMoveRow*>(Pair.Value);
		if (!Row || Row->AttackId.IsNone())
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
		Candidates.Add(Row);
		TotalWeight += static_cast<double>(Row->Weight);
	}

	if (Candidates.Num() == 0 || !FMath::IsFinite(TotalWeight) || TotalWeight <= 0.0)
	{
		return nullptr;
	}

	double Pick = static_cast<double>(RngStream.FRand()) * TotalWeight;
	for (const FBossMoveRow* Row : Candidates)
	{
		Pick -= static_cast<double>(Row->Weight);
		if (Pick < 0.0)
		{
			return Row;
		}
	}
	return Candidates.Last();
}
