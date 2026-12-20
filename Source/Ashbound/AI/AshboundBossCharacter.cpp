#include "AI/AshboundBossCharacter.h"
#include "AI/CombatAIComponent.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/PostureComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Combat/AshboundCameraShake.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PointLight.h"
#include "AshboundPlayerController.h"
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
		// Hide ALL unsimulated stiff cloth tendril chains on Sevarog so zero black spikes flare across the frame.
		for (const TCHAR* ClothBone : {
			TEXT("spine_cloth_bk_l_01"), TEXT("spine_cloth_bk_r_01"),
			TEXT("spine_cloth_fr_l_01"), TEXT("spine_cloth_fr_r_01"),
			TEXT("spine_cloth_l_01"), TEXT("spine_cloth_r_01"),
			TEXT("upperarm_cloth_l_01"), TEXT("upperarm_cloth_r_01"),
			TEXT("lowerarm_cloth_fr_l_01"), TEXT("lowerarm_cloth_fr_r_01"),
			TEXT("head_cloth_big_l_01"), TEXT("head_cloth_big_r_01"),
			TEXT("head_cloth_small_l_01"), TEXT("head_cloth_small_r_01") })
		{
			GetMesh()->HideBoneByName(ClothBone, PBO_None);
		}
		InitialMeshRelLocation = GetMesh()->GetRelativeLocation();
		InitialMeshRelRotation = GetMesh()->GetRelativeRotation();
		bCapturedInitialMeshTransform = true;
	}
	if (PostureComp)
	{
		PostureComp->OnDeathblowNodesChanged.AddDynamic(this, &AAshboundBossCharacter::HandleDeathblowNodesChanged);
		PostureComp->OnActorDied.AddDynamic(this, &AAshboundBossCharacter::HandleBossDied);
	}
	CaptureArenaAtmosphere();
}

void AAshboundBossCharacter::CaptureArenaAtmosphere()
{
	if (bCapturedArenaAtmosphere || !GetWorld())
	{
		return;
	}
	if (AExponentialHeightFog* FogActor = Cast<AExponentialHeightFog>(UGameplayStatics::GetActorOfClass(GetWorld(), AExponentialHeightFog::StaticClass())))
	{
		if (UExponentialHeightFogComponent* FC = FogActor->GetComponent())
		{
			ArenaFogComp = FC;
			BaseFogDensity = FC->FogDensity;
			BaseFogColor = FC->FogInscatteringLuminance;
		}
	}
	if (ADirectionalLight* DirActor = Cast<ADirectionalLight>(UGameplayStatics::GetActorOfClass(GetWorld(), ADirectionalLight::StaticClass())))
	{
		if (UDirectionalLightComponent* DC = Cast<UDirectionalLightComponent>(DirActor->GetLightComponent()))
		{
			ArenaMoonLightComp = DC;
			BaseMoonIntensity = DC->Intensity;
		}
	}
	TArray<AActor*> PLs;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), APointLight::StaticClass(), PLs);
	for (AActor* A : PLs)
	{
		if (APointLight* PL = Cast<APointLight>(A); PL && PL->GetActorLocation().X > 600.0f)
		{
			if (UPointLightComponent* PLC = Cast<UPointLightComponent>(PL->GetLightComponent()))
			{
				const FLinearColor Col = PLC->GetLightColor();
				if (Col.B > Col.R + 0.05f)
				{
					ArenaMoonPoolComp = PLC;
					BaseMoonPoolColor = Col;
					BaseMoonPoolIntensity = PLC->Intensity;
					break;
				}
			}
		}
	}
	bCapturedArenaAtmosphere = ArenaFogComp.IsValid() || ArenaMoonLightComp.IsValid() || ArenaMoonPoolComp.IsValid();
}

void AAshboundBossCharacter::ApplyArenaAtmosphereBlend(float Alpha)
{
	const float A = FMath::Clamp(Alpha, 0.0f, 1.0f);
	if (UExponentialHeightFogComponent* FC = ArenaFogComp.Get())
	{
		FC->SetFogDensity(FMath::Lerp(BaseFogDensity, FMath::Max(BaseFogDensity * 2.1f, BaseFogDensity + 0.018f), A));
		FC->SetFogInscatteringColor(FMath::Lerp(BaseFogColor, FLinearColor(0.06f, 0.14f, 0.11f, 1.0f), A * 0.72f));
	}
	if (UDirectionalLightComponent* DC = ArenaMoonLightComp.Get())
	{
		DC->SetIntensity(FMath::Lerp(BaseMoonIntensity, BaseMoonIntensity * 0.62f, A));
	}
	if (UPointLightComponent* PLC = ArenaMoonPoolComp.Get())
	{
		PLC->SetLightColor(FMath::Lerp(BaseMoonPoolColor, FLinearColor(0.24f, 0.85f, 0.56f, 1.0f), A * 0.75f));
		PLC->SetIntensity(FMath::Lerp(BaseMoonPoolIntensity, BaseMoonPoolIntensity * 1.45f, A));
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
	bPhase2AtmosphereActive = false;
	if (Phase2AuraComp)
	{
		Phase2AuraComp->Deactivate();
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
				USoundAttenuation* Attn = CombatStateComp->FeedbackData->CombatAttenuation.Get();
				const float VolScale = CombatStateComp->SFXVolumeScale;
				if (CombatStateComp->FeedbackData->BossDeathSFX)
				{
					UGameplayStatics::PlaySoundAtLocation(GetWorld(), CombatStateComp->FeedbackData->BossDeathSFX, GetActorLocation(), 0.94f * VolScale, 1.0f, 0.0f, Attn);
				}
				if (CombatStateComp->FeedbackData->DeathEffortSFX)
				{
					UGameplayStatics::PlaySoundAtLocation(GetWorld(), CombatStateComp->FeedbackData->DeathEffortSFX, GetActorLocation(), 0.22f * VolScale, 0.96f, 0.0f, Attn);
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
					if (CombatStateComp->FeedbackData->HammerSlamImpactVFX)
					{
						UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), CombatStateComp->FeedbackData->HammerSlamImpactVFX, GetActorLocation() + FVector(0.0f, 0.0f, 20.0f), FRotator::ZeroRotator, FVector(0.85f));
					}
				}
			}
		}
	}
	if (GetWorld())
	{
		if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetWorld()->GetFirstPlayerController()))
		{
			PC->PlayFloatingVoiceBeat(TEXT("DLG_Death_Sev_ForNow"), BossDisplayName, FText::FromString(TEXT("For now...")), true);
		}
	}
}

void AAshboundBossCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Smoothly blend Phase II moonlight-dim + emerald-ash fog atmosphere!
	const float TargetAtmo = bPhase2AtmosphereActive ? 1.0f : 0.0f;
	if (bCapturedArenaAtmosphere && !FMath::IsNearlyEqual(Phase2AtmosphereBlend, TargetAtmo, 0.005f))
	{
		Phase2AtmosphereBlend = FMath::FInterpTo(Phase2AtmosphereBlend, TargetAtmo, DeltaSeconds, bPhase2AtmosphereActive ? 1.8f : 1.1f);
		if (FMath::IsNearlyEqual(Phase2AtmosphereBlend, TargetAtmo, 0.005f))
		{
			Phase2AtmosphereBlend = TargetAtmo;
		}
		ApplyArenaAtmosphereBlend(Phase2AtmosphereBlend);
	}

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
			else if (CombatStateComp->FeedbackData->AshEmbersVFX)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), CombatStateComp->FeedbackData->AshEmbersVFX, GetActorLocation() - FVector(0.0f, 0.0f, 30.0f), FRotator::ZeroRotator, FVector(1.0f));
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
	bPhase2AtmosphereActive = false;
	Phase2AtmosphereBlend = 0.0f;
	SetArmorMorphStage(0.0f, 0.0f);
	if (bCapturedArenaAtmosphere)
	{
		ApplyArenaAtmosphereBlend(0.0f);
	}
	if (Phase2AuraComp)
	{
		Phase2AuraComp->Deactivate();
	}

	if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		SkelMesh->bPauseAnims = false;
		SkelMesh->SetHiddenInGame(false, true);
		if (bCapturedInitialMeshTransform)
		{
			SkelMesh->SetRelativeLocation(InitialMeshRelLocation);
			SkelMesh->SetRelativeRotation(InitialMeshRelRotation);
		}
	}

	Super::ResetCombatActor_Implementation();
	OnBossPhaseChanged.Broadcast(1);
}

void AAshboundBossCharacter::SetArmorMorphStage(float Stage2Weight, float Stage3Weight)
{
	if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		SkelMesh->SetMorphTarget(TEXT("geo_stage_2_Morph"), FMath::Clamp(Stage2Weight, 0.0f, 1.0f));
		SkelMesh->SetMorphTarget(TEXT("geo_stage_2_spine_Morph"), FMath::Clamp(Stage2Weight, 0.0f, 1.0f));
		SkelMesh->SetMorphTarget(TEXT("geo_stage_3_Morph"), FMath::Clamp(Stage3Weight, 0.0f, 1.0f));
	}
}

void AAshboundBossCharacter::HandleDeathblowNodesChanged(int32 RemainingNodes, int32 MaxNodes)
{
	if (MaxNodes >= 2 && RemainingNodes <= 1 && CombatAIComp && CombatAIComp->GetCurrentPhase() < 2)
	{
		CombatAIComp->SetPhase(2);
		CombatAIComp->DecisionIntervalSec = 0.26f;
		CombatAIComp->QueuePhase2TransitionOpener();
		CaptureArenaAtmosphere();
		bPhase2AtmosphereActive = true;
		SetArmorMorphStage(1.0f, 1.0f);
		// Phase 2 dramatic visual & audio escalation: Niagara emerald-ash aura + moonlight shift + burst + roar!
		if (CombatStateComp && CombatStateComp->FeedbackData && GetMesh())
		{
			if (CombatStateComp->FeedbackData->BossPhase2AuraVFX && !Phase2AuraComp)
			{
				Phase2AuraComp = UNiagaraFunctionLibrary::SpawnSystemAttached(
					CombatStateComp->FeedbackData->BossPhase2AuraVFX,
					GetMesh(),
					TEXT("pelvis"),
					FVector::ZeroVector,
					FRotator::ZeroRotator,
					EAttachLocation::SnapToTarget,
					/*bAutoDestroy=*/false);
			}
			if (Phase2AuraComp)
			{
				Phase2AuraComp->SetRelativeScale3D(FVector(0.85f));
				Phase2AuraComp->Activate(true);
			}
			if (GetWorld())
			{
				if (CombatStateComp->FeedbackData->AshEmbersVFX)
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), CombatStateComp->FeedbackData->AshEmbersVFX, GetActorLocation() + FVector(0.0f, 0.0f, 40.0f), FRotator::ZeroRotator, FVector(1.1f));
				}
				USoundBase* PhaseRoar = CombatStateComp->FeedbackData->BossRoarSFX
					? CombatStateComp->FeedbackData->BossRoarSFX.Get()
					: CombatStateComp->FeedbackData->BossDeathSFX.Get();
				if (PhaseRoar)
				{
					UGameplayStatics::PlaySoundAtLocation(
						GetWorld(),
						PhaseRoar,
						GetActorLocation(),
						0.42f * CombatStateComp->SFXVolumeScale,
						CombatStateComp->FeedbackData->BossRoarSFX ? 0.96f : 1.00f,
						0.0f,
						CombatStateComp->FeedbackData->CombatAttenuation.Get());
				}
				if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
				{
					TSubclassOf<UCameraShakeBase> Shake = CombatStateComp->FeedbackData->HammerSlamCameraShake
						? CombatStateComp->FeedbackData->HammerSlamCameraShake
						: TSubclassOf<UCameraShakeBase>(UAshboundHammerSlamCameraShake::StaticClass());
					PC->ClientStartCameraShake(Shake, 1.65f);
				}
			}
		}
		if (GetWorld())
		{
			if (AAshboundPlayerController* APC = Cast<AAshboundPlayerController>(GetWorld()->GetFirstPlayerController()))
			{
				APC->PlayFloatingVoiceBeat(TEXT("DLG_P2_Sev_DoNotDie"), BossDisplayName, FText::FromString(TEXT("I do not die.")), true);
			}
		}
		OnBossPhaseChanged.Broadcast(2);
	}
}
