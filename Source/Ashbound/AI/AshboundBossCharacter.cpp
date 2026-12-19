#include "AI/AshboundBossCharacter.h"
#include "AI/CombatAIComponent.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/PostureComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "NiagaraFunctionLibrary.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Kismet/GameplayStatics.h"

AAshboundBossCharacter::AAshboundBossCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	if (GetCapsuleComponent())
	{
		GetCapsuleComponent()->InitCapsuleSize(46.0f, 104.0f);
		GetCapsuleComponent()->CanCharacterStepUpOn = ECB_No;
	}
	if (GetMesh())
	{
		GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -104.0f));
		GetMesh()->SetRelativeScale3D(FVector(1.08f, 1.08f, 1.08f));
	}
	if (PostureComp)
	{
		PostureComp->MaxHealth = 220.0f;
		PostureComp->MaxPosture = 160.0f;
		PostureComp->BasePostureRegenPerSec = 14.0f;
		PostureComp->MaxDeathblowNodes = 2;
	}
	if (CombatStateComp)
	{
		// Drive a clean grounded collapse instead of Sevarog's floating Death_front (which flips skirt bones skyward).
		CombatStateComp->bSkipDefaultDeathMontage = true;
	}
	if (CombatAIComp)
	{
		CombatAIComp->bIsFeelGauntletDummy = false;
		CombatAIComp->bAwaitEncounterActivation = true;
		CombatAIComp->DeflectReactionChance = 0.60f;
		CombatAIComp->BlockReactionChance = 0.25f;
		CombatAIComp->DecisionIntervalSec = 0.35f;
	}
}

void AAshboundBossCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (GetMesh())
	{
		InitialMeshRelLocation = GetMesh()->GetRelativeLocation();
		InitialMeshRelRotation = GetMesh()->GetRelativeRotation();
		bCapturedInitialMeshTransform = true;
	}
	if (PostureComp)
	{
		PostureComp->OnDeathblowNodesChanged.AddDynamic(this, &AAshboundBossCharacter::HandleDeathblowNodesChanged);
		PostureComp->OnActorDied.AddDynamic(this, &AAshboundBossCharacter::HandleBossDied);
	}
}

void AAshboundBossCharacter::HandleBossDied(AActor* DeadActor)
{
	if (bBossDeathSequenceActive)
	{
		return;
	}
	bBossDeathSequenceActive = true;
	bBossDeathAnimPaused = false;
	bBossDeathSettleBurstDone = false;
	BossDeathElapsed = 0.0f;
	if (Phase2AuraComp)
	{
		Phase2AuraComp->DeactivateSystem();
	}

	if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		SkelMesh->bPauseAnims = false;
		// Play Sevarog's hunched defeat stagger (Stun_Start) cleanly instead of upside-down Death_front!
		if (CombatStateComp && CombatStateComp->FeedbackData)
		{
			if (UAnimInstance* AnimInst = SkelMesh->GetAnimInstance())
			{
				AnimInst->StopAllMontages(0.08f);
				if (UAnimMontage* CollapseAnim = CombatStateComp->FeedbackData->PostureBrokenMontage.Get())
				{
					AnimInst->Montage_Play(CollapseAnim, 0.72f);
				}
			}
			if (GetWorld())
			{
				if (CombatStateComp->FeedbackData->BossDeathSFX)
				{
					UGameplayStatics::PlaySoundAtLocation(GetWorld(), CombatStateComp->FeedbackData->BossDeathSFX, GetActorLocation(), 1.15f, 1.0f);
				}
				if (CombatStateComp->FeedbackData->DeathblowVFX)
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), CombatStateComp->FeedbackData->DeathblowVFX, GetActorLocation() + FVector(0.0f, 0.0f, 30.0f));
				}
				else
				{
					if (CombatStateComp->FeedbackData->FleshHitVFX)
					{
						UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), CombatStateComp->FeedbackData->FleshHitVFX, GetActorLocation() + FVector(0.0f, 0.0f, 30.0f));
					}
					if (CombatStateComp->FeedbackData->HammerSlamImpactFX)
					{
						UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), CombatStateComp->FeedbackData->HammerSlamImpactFX, GetActorLocation() + FVector(0.0f, 0.0f, 20.0f), FRotator::ZeroRotator, FVector(0.28f), true);
					}
				}
			}
		}
	}
}

void AAshboundBossCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bBossDeathSequenceActive || !GetMesh())
	{
		return;
	}

	BossDeathElapsed += DeltaSeconds;
	USkeletalMeshComponent* SkelMesh = GetMesh();

	// Freeze the hunched kneel pose right at the bottom of Stun_Start before any blend-back to Idle/Death_front!
	if (!bBossDeathAnimPaused && BossDeathElapsed >= 1.25f)
	{
		SkelMesh->bPauseAnims = true;
		bBossDeathAnimPaused = true;
	}

	// Smoothly drop Sevarog down flush onto the stone flagstones so his lower wraith cloak tucks under Z=0
	// and bow his torso gently forward (~24 deg toward his front) — reads unmistakably as felled & dead.
	const float DropAlpha = FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp(BossDeathElapsed / 1.95f, 0.0f, 1.0f), 2.1f);
	const float TiltAlpha = FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp((BossDeathElapsed - 0.35f) / 1.55f, 0.0f, 1.0f), 2.0f);

	FVector TargetLoc = InitialMeshRelLocation;
	TargetLoc.Z = InitialMeshRelLocation.Z - 76.0f * DropAlpha;
	SkelMesh->SetRelativeLocation(TargetLoc);

	// Mesh faces +Y in local space (RelativeRotation Yaw=-90). Rotating +Roll bows him cleanly forward toward the ground.
	const FRotator BowOffset(0.0f, 0.0f, 24.0f * TiltAlpha);
	const FQuat FinalRot = FQuat(InitialMeshRelRotation) * FQuat(BowOffset);
	SkelMesh->SetRelativeRotation(FinalRot.Rotator());

	if (!bBossDeathSettleBurstDone && BossDeathElapsed >= 1.40f)
	{
		bBossDeathSettleBurstDone = true;
		if (CombatStateComp && CombatStateComp->FeedbackData && GetWorld())
		{
			if (CombatStateComp->FeedbackData->DeathblowVFX)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), CombatStateComp->FeedbackData->DeathblowVFX, GetActorLocation() - FVector(0.0f, 0.0f, 40.0f));
			}
			else if (CombatStateComp->FeedbackData->AshEmbersFX)
			{
				UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), CombatStateComp->FeedbackData->AshEmbersFX, GetActorLocation() - FVector(0.0f, 0.0f, 30.0f), FRotator::ZeroRotator, FVector(0.65f), true);
			}
		}
	}

	// Elden Ring Demigod Felled flourish: once settled, softly sink remains into ash so no stiff corpse blocks sightlines.
	if (BossDeathElapsed >= 3.8f)
	{
		const float AshAlpha = FMath::Clamp((BossDeathElapsed - 3.8f) / 2.2f, 0.0f, 1.0f);
		FVector SinkLoc = InitialMeshRelLocation;
		SinkLoc.Z = InitialMeshRelLocation.Z - 76.0f - 150.0f * AshAlpha;
		SkelMesh->SetRelativeLocation(SinkLoc);
		if (AshAlpha >= 1.0f)
		{
			SkelMesh->SetHiddenInGame(true, true);
			bBossDeathSequenceActive = false;
		}
	}
}

void AAshboundBossCharacter::ResetCombatActor_Implementation()
{
	bBossDeathSequenceActive = false;
	bBossDeathAnimPaused = false;
	bBossDeathSettleBurstDone = false;
	BossDeathElapsed = 0.0f;
	if (Phase2AuraComp)
	{
		Phase2AuraComp->DeactivateSystem();
	}

	if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		SkelMesh->bPauseAnims = false;
		SkelMesh->SetHiddenInGame(false, false);
		if (bCapturedInitialMeshTransform)
		{
			SkelMesh->SetRelativeLocation(InitialMeshRelLocation);
			SkelMesh->SetRelativeRotation(InitialMeshRelRotation);
		}
	}

	Super::ResetCombatActor_Implementation();
	OnBossPhaseChanged.Broadcast(1);
}

void AAshboundBossCharacter::HandleDeathblowNodesChanged(int32 RemainingNodes, int32 MaxNodes)
{
	if (MaxNodes >= 2 && RemainingNodes <= 1 && CombatAIComp && CombatAIComp->GetCurrentPhase() < 2)
	{
		CombatAIComp->SetPhase(2);
		CombatAIComp->DecisionIntervalSec = 0.26f;
		// Phase 2 dramatic visual & audio escalation: swirling soul aura + burst + menacing roar!
		if (CombatStateComp && CombatStateComp->FeedbackData && GetMesh())
		{
			if (CombatStateComp->FeedbackData->BossPhase2AuraFX && !Phase2AuraComp)
			{
				Phase2AuraComp = UGameplayStatics::SpawnEmitterAttached(
					CombatStateComp->FeedbackData->BossPhase2AuraFX,
					GetMesh(),
					TEXT("pelvis"),
					FVector::ZeroVector,
					FRotator::ZeroRotator,
					EAttachLocation::SnapToTarget,
					/*bAutoDestroy=*/false);
			}
			if (Phase2AuraComp)
			{
				Phase2AuraComp->SetRelativeScale3D(FVector(0.68f));
				Phase2AuraComp->ActivateSystem(true);
			}
			if (GetWorld())
			{
				if (CombatStateComp->FeedbackData->AshEmbersFX)
				{
					UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), CombatStateComp->FeedbackData->AshEmbersFX, GetActorLocation() + FVector(0.0f, 0.0f, 40.0f), FRotator::ZeroRotator, FVector(0.65f), true);
				}
				USoundBase* PhaseRoar = CombatStateComp->FeedbackData->BossRoarSFX
					? CombatStateComp->FeedbackData->BossRoarSFX.Get()
					: CombatStateComp->FeedbackData->BossDeathSFX.Get();
				if (PhaseRoar)
				{
					UGameplayStatics::PlaySoundAtLocation(GetWorld(), PhaseRoar, GetActorLocation(), 1.05f * CombatStateComp->SFXVolumeScale, CombatStateComp->FeedbackData->BossRoarSFX ? 1.0f : 1.32f);
				}
				if (APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && CombatStateComp->FeedbackData->HeavyHitCameraShake)
				{
					PC->ClientStartCameraShake(CombatStateComp->FeedbackData->HeavyHitCameraShake, 1.5f);
				}
			}
		}
		OnBossPhaseChanged.Broadcast(2);
	}
}
