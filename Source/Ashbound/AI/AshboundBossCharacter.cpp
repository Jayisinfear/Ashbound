#include "AI/AshboundBossCharacter.h"
#include "AI/CombatAIComponent.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/PostureComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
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
#include "Materials/MaterialInstanceDynamic.h"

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
	ApplyRimOverlay(1.0f);

	if (GetMesh())
	{
		HideUnwantedClothBones();
		InitialMeshRelLocation = GetMesh()->GetRelativeLocation();
		InitialMeshRelRotation = GetMesh()->GetRelativeRotation();
		ActiveMeshScale = GetMesh()->GetRelativeScale3D().Z;
		bCapturedInitialMeshTransform = true;
	}
	if (PostureComp)
	{
		PostureComp->OnDeathblowNodesChanged.AddDynamic(this, &AAshboundBossCharacter::HandleDeathblowNodesChanged);
		PostureComp->OnActorDied.AddDynamic(this, &AAshboundBossCharacter::HandleBossDied);
	}
	if (bUseArenaStoryEffects) { CaptureArenaAtmosphere(); }
}

void AAshboundBossCharacter::HideUnwantedClothBones()
{
	USkeletalMeshComponent* SkelMesh = GetMesh();
	if (!SkelMesh)
	{
		return;
	}
	// Hide unsimulated stiff cloth tendril chains on Sevarog skins so zero black spikes flare across the frame.
	for (const TCHAR* ClothBone : {
		TEXT("spine_cloth_bk_l_01"), TEXT("spine_cloth_bk_r_01"),
		TEXT("spine_cloth_fr_l_01"), TEXT("spine_cloth_fr_r_01"),
		TEXT("spine_cloth_l_01"), TEXT("spine_cloth_r_01"),
		TEXT("upperarm_cloth_l_01"), TEXT("upperarm_cloth_r_01"),
		TEXT("lowerarm_cloth_fr_l_01"), TEXT("lowerarm_cloth_fr_r_01"),
		TEXT("head_cloth_big_l_01"), TEXT("head_cloth_big_r_01"),
		TEXT("head_cloth_small_l_01"), TEXT("head_cloth_small_r_01") })
	{
		if (SkelMesh->GetBoneIndex(ClothBone) != INDEX_NONE)
		{
			SkelMesh->HideBoneByName(ClothBone, PBO_None);
		}
	}
}

void AAshboundBossCharacter::ApplyRimOverlay(float IntensityMultiplier)
{
	if (!GuardianRimMaterial)
	{
		return;
	}
	if (!ActiveRimMaterial)
	{
		ActiveRimMaterial = UMaterialInstanceDynamic::Create(GuardianRimMaterial, this);
	}
	if (!ActiveRimMaterial)
	{
		return;
	}
	const FLinearColor ScaledRim(
		GuardianRimColor.R * IntensityMultiplier,
		GuardianRimColor.G * IntensityMultiplier,
		GuardianRimColor.B * IntensityMultiplier,
		GuardianRimColor.A);
	ActiveRimMaterial->SetVectorParameterValue(TEXT("RimColor"), ScaledRim);
	if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		SkelMesh->SetOverlayMaterial(ActiveRimMaterial);
	}
	if (USkeletalMeshComponent* BodyOverlay = GetVisualBodyMesh(); BodyOverlay && BodyOverlay->GetSkeletalMeshAsset())
	{
		BodyOverlay->SetOverlayMaterial(ActiveRimMaterial);
	}
}

void AAshboundBossCharacter::EnsureGuardianAuraLight()
{
	if (GuardianAuraLight || !GetMesh())
	{
		return;
	}
	USkeletalMeshComponent* SkelMesh = GetMesh();
	const FName AttachSocket = (SkelMesh->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE) ? FName(TEXT("pelvis")) : NAME_None;
	GuardianAuraLight = NewObject<UPointLightComponent>(this, TEXT("GuardianAuraLight"));
	AddInstanceComponent(GuardianAuraLight);
	GuardianAuraLight->SetupAttachment(SkelMesh, AttachSocket);
	GuardianAuraLight->SetRelativeLocation(FVector(0.0f, 0.0f, 20.0f));
	GuardianAuraLight->SetCastShadows(false);
	GuardianAuraLight->SetAttenuationRadius(340.0f);
	GuardianAuraLight->SetLightColor(Phase2AuraColor);
	GuardianAuraLight->SetIntensity(0.0f);
	GuardianAuraLight->RegisterComponent();
}

void AAshboundBossCharacter::UpdateAuraLightVisual()
{
	if (!GuardianAuraLight)
	{
		return;
	}
	GuardianAuraLight->SetLightColor(Phase2AuraColor);
	if (bBossDeathSequenceActive)
	{
		GuardianAuraLight->SetIntensity(0.0f);
		return;
	}
	const float BaseIntensity = bPhase2VisualsActive ? 1450.0f : 260.0f;
	const float AwakenBoost = (AwakenLightTimer > 0.0f) ? (1200.0f * FMath::Clamp(AwakenLightTimer / 1.2f, 0.0f, 1.0f)) : 0.0f;
	GuardianAuraLight->SetAttenuationRadius(bPhase2VisualsActive ? 460.0f : 320.0f);
	GuardianAuraLight->SetIntensity(BaseIntensity + AwakenBoost);
}

void AAshboundBossCharacter::ApplyGuardianVisualProfile(const FGuardianBossProfile& Profile)
{
	USkeletalMeshComponent* SkelMesh = GetMesh();
	if (SkelMesh)
	{
		if (Profile.SkinMesh)
		{
			SkelMesh->SetSkeletalMesh(Profile.SkinMesh, false);
		}
		SkelMesh->SetVisibility(true, true);
		SkelMesh->SetHiddenInGame(false, true);
		HideUnwantedClothBones();

		const float NewScale = FMath::Clamp(Profile.MeshScale, 0.5f, 2.5f);
		ActiveMeshScale = NewScale;
		SkelMesh->SetRelativeScale3D(FVector(NewScale));

		// Gently scale capsule to match towering guardians while keeping feet planted at ground level.
		if (UCapsuleComponent* Cap = GetCapsuleComponent())
		{
			const float OldHalfHeight = Cap->GetUnscaledCapsuleHalfHeight();
			const float Ratio = FMath::Clamp(NewScale / 1.08f, 0.95f, 1.22f);
			const float NewRadius = FMath::RoundToFloat(46.0f * Ratio);
			const float NewHalfHeight = FMath::RoundToFloat(104.0f * Ratio);
			Cap->SetCapsuleSize(NewRadius, NewHalfHeight, true);
			const float DeltaZ = NewHalfHeight - OldHalfHeight;
			if (!FMath::IsNearlyZero(DeltaZ))
			{
				CapsuleSpawnDeltaZ += DeltaZ;
				AddActorWorldOffset(FVector(0.0f, 0.0f, DeltaZ), false, nullptr, ETeleportType::TeleportPhysics);
			}
			SkelMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -NewHalfHeight));
		}

		InitialMeshRelLocation = SkelMesh->GetRelativeLocation();
		InitialMeshRelRotation = SkelMesh->GetRelativeRotation();
		bCapturedInitialMeshTransform = true;
	}

	if (Profile.RimMaterial)
	{
		GuardianRimMaterial = Profile.RimMaterial;
		ActiveRimMaterial = nullptr;
	}
	else if (!GuardianRimMaterial)
	{
		GuardianRimMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ashbound/World/M_GuardianRim.M_GuardianRim"));
	}
	GuardianRimColor = Profile.RimColor;
	Phase2AuraColor = Profile.Phase2AuraColor;
	BaseStage2Morph = FMath::Clamp(Profile.BaseStage2Morph, 0.0f, 1.0f);
	BaseStage3Morph = FMath::Clamp(Profile.BaseStage3Morph, 0.0f, 1.0f);
	Phase2Stage2Morph = FMath::Clamp(Profile.Phase2Stage2Morph, 0.0f, 1.0f);
	Phase2Stage3Morph = FMath::Clamp(Profile.Phase2Stage3Morph, 0.0f, 1.0f);

	ApplyRimOverlay(bPhase2VisualsActive ? 2.1f : 1.15f);
	EnsureGuardianAuraLight();
	UpdateAuraLightVisual();
	SetArmorMorphStage(bPhase2VisualsActive ? Phase2Stage2Morph : BaseStage2Morph,
		bPhase2VisualsActive ? Phase2Stage3Morph : BaseStage3Morph);

	if (PostureComp && Profile.MaxHealth > 0.0f)
	{
		PostureComp->MaxHealth = Profile.MaxHealth;
		if (Profile.MaxPosture > 0.0f)
		{
			PostureComp->MaxPosture = Profile.MaxPosture;
		}
		PostureComp->RestoreAll();
	}

	if (CombatAIComp && Profile.CombatStyle != ECombatAIStyle::Auto)
	{
		const float ValidDecision = FMath::Max(Profile.DecisionIntervalSec, 0.05f);
		const float ValidDist = FMath::Max(Profile.PreferredCombatDist, 0.0f);
		const float ValidDeflect = FMath::Clamp(Profile.DeflectReactionChance, 0.0f, 1.0f);
		const float ValidBlock = FMath::Clamp(Profile.BlockReactionChance, 0.0f, 1.0f - ValidDeflect);
		ConfiguredDecisionIntervalSec = ValidDecision;
		CombatAIComp->CombatStyle = Profile.CombatStyle;
		CombatAIComp->PreferredCombatDist = ValidDist;
		CombatAIComp->DecisionIntervalSec = ValidDecision;
		CombatAIComp->DeflectReactionChance = ValidDeflect;
		CombatAIComp->BlockReactionChance = ValidBlock;
	}
}

void AAshboundBossCharacter::TriggerAwakenFlourish()
{
	AwakenLightTimer = 1.2f;
	EnsureGuardianAuraLight();
	UpdateAuraLightVisual();
	ApplyRimOverlay(1.85f);
	if (CombatStateComp && CombatStateComp->FeedbackData && GetWorld())
	{
		if (CombatStateComp->FeedbackData->AshEmbersVFX)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				GetWorld(),
				CombatStateComp->FeedbackData->AshEmbersVFX,
				GetActorLocation() + FVector(0.0f, 0.0f, 35.0f),
				FRotator::ZeroRotator,
				FVector(1.05f * FMath::Clamp(ActiveMeshScale / 1.08f, 0.9f, 1.35f)));
		}
	}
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
	bPhase2VisualsActive = false;
	AwakenLightTimer = 0.0f;
	UpdateAuraLightVisual();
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
	if (bUseArenaStoryEffects && GetWorld())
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

	if (AwakenLightTimer > 0.0f)
	{
		AwakenLightTimer = FMath::Max(0.0f, AwakenLightTimer - DeltaSeconds);
		UpdateAuraLightVisual();
		if (AwakenLightTimer <= 0.0f)
		{
			ApplyRimOverlay(bPhase2VisualsActive ? 2.1f : 1.15f);
		}
	}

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
	const float ScaleDrop = FMath::Clamp(ActiveMeshScale / 1.08f, 0.95f, 1.35f);
	const float DropAlpha = FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp(BossDeathElapsed / 1.95f, 0.0f, 1.0f), 2.1f);
	const float TiltAlpha = FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp((BossDeathElapsed - 0.35f) / 1.55f, 0.0f, 1.0f), 2.0f);

	FVector TargetLoc = InitialMeshRelLocation;
	TargetLoc.Z = InitialMeshRelLocation.Z - (76.0f * ScaleDrop) * DropAlpha;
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
		SinkLoc.Z = InitialMeshRelLocation.Z - (76.0f * ScaleDrop) - (150.0f * ScaleDrop) * AshAlpha;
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
	if (bWorldGuardianDefeated) { return; }
	bBossDeathSequenceActive = false;
	bBossDeathAnimPaused = false;
	bBossDeathSettleBurstDone = false;
	BossDeathElapsed = 0.0f;
	bPhase2AtmosphereActive = false;
	bPhase2VisualsActive = false;
	Phase2AtmosphereBlend = 0.0f;
	AwakenLightTimer = 0.0f;
	SetArmorMorphStage(BaseStage2Morph, BaseStage3Morph);
	ApplyRimOverlay(GuardianAuraLight ? 1.15f : 1.0f);
	UpdateAuraLightVisual();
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
	if (!FMath::IsNearlyZero(CapsuleSpawnDeltaZ))
	{
		AddActorWorldOffset(FVector(0.0f, 0.0f, CapsuleSpawnDeltaZ), false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (CombatAIComp && ConfiguredDecisionIntervalSec > 0.0f && CombatAIComp->GetCombatStyle() != ECombatAIStyle::Auto)
	{
		CombatAIComp->DecisionIntervalSec = ConfiguredDecisionIntervalSec;
	}
	OnBossPhaseChanged.Broadcast(1);
}

void AAshboundBossCharacter::SetArmorMorphStage(float Stage2Weight, float Stage3Weight)
{
	USkeletalMeshComponent* SkelMesh = GetMesh();
	USkeletalMesh* MeshAsset = SkelMesh ? SkelMesh->GetSkeletalMeshAsset() : nullptr;
	if (!SkelMesh || !MeshAsset)
	{
		return;
	}
	auto TrySetMorph = [SkelMesh, MeshAsset](FName MorphName, float Weight)
	{
		if (MeshAsset->FindMorphTarget(MorphName) != nullptr)
		{
			SkelMesh->SetMorphTarget(MorphName, FMath::Clamp(Weight, 0.0f, 1.0f));
		}
	};
	TrySetMorph(TEXT("geo_stage_2_Morph"), Stage2Weight);
	TrySetMorph(TEXT("geo_stage_2_spine_Morph"), Stage2Weight);
	TrySetMorph(TEXT("geo_stage_3_Morph"), Stage3Weight);
}

void AAshboundBossCharacter::HandleDeathblowNodesChanged(int32 RemainingNodes, int32 MaxNodes)
{
	if (MaxNodes >= 2 && RemainingNodes <= 1 && CombatAIComp && CombatAIComp->GetCurrentPhase() < 2)
	{
		CombatAIComp->SetPhase(2);
		CombatAIComp->DecisionIntervalSec = (CombatAIComp->GetCombatStyle() == ECombatAIStyle::Auto)
			? 0.26f
			: FMath::Max(0.18f, CombatAIComp->DecisionIntervalSec * 0.76f);
		CombatAIComp->QueuePhase2TransitionOpener();
		bPhase2VisualsActive = true;
		if (bUseArenaStoryEffects) { CaptureArenaAtmosphere(); bPhase2AtmosphereActive = true; }
		SetArmorMorphStage(Phase2Stage2Morph, Phase2Stage3Morph);
		ApplyRimOverlay(2.1f);
		EnsureGuardianAuraLight();
		UpdateAuraLightVisual();
		// Phase 2 dramatic visual & audio escalation: Niagara aura on real visible mesh + rim flare + burst + roar!
		if (CombatStateComp && CombatStateComp->FeedbackData && GetMesh())
		{
			if (CombatStateComp->FeedbackData->BossPhase2AuraVFX && !Phase2AuraComp)
			{
				const FName AttachSocket = (GetMesh()->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE) ? FName(TEXT("pelvis")) : NAME_None;
				Phase2AuraComp = UNiagaraFunctionLibrary::SpawnSystemAttached(
					CombatStateComp->FeedbackData->BossPhase2AuraVFX,
					GetMesh(),
					AttachSocket,
					FVector::ZeroVector,
					FRotator::ZeroRotator,
					EAttachLocation::SnapToTarget,
					/*bAutoDestroy=*/false);
			}
			if (Phase2AuraComp)
			{
				Phase2AuraComp->SetRelativeScale3D(FVector(0.85f * FMath::Clamp(ActiveMeshScale / 1.08f, 0.95f, 1.35f)));
				Phase2AuraComp->SetVariableLinearColor(TEXT("User.Color"), Phase2AuraColor);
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
					const AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(PC);
					PC->ClientStartCameraShake(Shake, 1.65f * (AshPC ? AshPC->GetCameraShakeScale() : 1.0f));
				}
			}
		}
		if (bUseArenaStoryEffects && GetWorld())
		{
			if (AAshboundPlayerController* APC = Cast<AAshboundPlayerController>(GetWorld()->GetFirstPlayerController()))
			{
				APC->PlayFloatingVoiceBeat(TEXT("DLG_P2_Sev_DoNotDie"), BossDisplayName, FText::FromString(TEXT("I do not die.")), true);
			}
		}
		OnBossPhaseChanged.Broadcast(2);
	}
}
