#include "Animation/AshboundAnimInstance.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Combat/AshboundGameplayTags.h"
#include "AI/AshboundBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "KismetAnimationLibrary.h"

void UAshboundAnimInstance::CacheOwnerReferences()
{
	CachedCharacter = Cast<ACharacter>(TryGetPawnOwner());
	if (!CachedCharacter)
	{
		return;
	}
	CachedMovement = CachedCharacter->GetCharacterMovement();
	CachedCombatState = CachedCharacter->FindComponentByClass<UCombatStateComponent>();
	CachedPosture = CachedCharacter->FindComponentByClass<UPostureComponent>();
	bIsBossOwner = (Cast<AAshboundBossCharacter>(CachedCharacter) != nullptr);
	if (USkeletalMeshComponent* SkelMesh = CachedCharacter->GetMesh(); SkelMesh && !bCapturedBaseMeshZ)
	{
		BaseMeshRelZ = SkelMesh->GetRelativeLocation().Z;
		bCapturedBaseMeshZ = true;
	}
}

void UAshboundAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	CacheOwnerReferences();
}

void UAshboundAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (!CachedCharacter)
	{
		CacheOwnerReferences();
		if (!CachedCharacter)
		{
			return;
		}
	}

	const FVector Velocity = CachedCharacter->GetVelocity();
	const FVector HorizontalVel(Velocity.X, Velocity.Y, 0.0f);
	GroundSpeed = HorizontalVel.Size();
	MovementDirection = UKismetAnimationLibrary::CalculateDirection(HorizontalVel, CachedCharacter->GetActorRotation());
	bShouldMove = (GroundSpeed > 3.0f);
	bIsAirborne = CachedMovement ? CachedMovement->IsFalling() : false;

	if (CachedCombatState)
	{
		ActiveCombatTags = CachedCombatState->GetActiveTags();
		bIsLockedOn = CachedCombatState->HasTag(AshboundTags::Status_LockedOn);
		bIsGuarding = CachedCombatState->HasTag(AshboundTags::Action_Guarding);
		bIsPostureBroken = CachedCombatState->HasTag(AshboundTags::Status_PostureBroken);
		bIsHealing = CachedCombatState->HasTag(AshboundTags::Action_Healing);
		bIsDead = CachedCombatState->HasTag(AshboundTags::Status_Dead);
	}

	// Subtle upper-body idle breathing & guard/strafe posture sway (consumed by AnimGraph ModifyBone node).
	const float BoundedDelta = FMath::Clamp(DeltaSeconds, 0.0f, 0.1f);
	BreathClock += BoundedDelta;
	const float BreathFreq = bIsLockedOn ? 2.6f : 1.7f;
	const float BreathAmp = bIsLockedOn ? 1.8f : 1.1f;
	UpperBodyBreathPitch = FMath::Sin(BreathClock * BreathFreq) * BreathAmp;
	UpperBodyBreathRot = FRotator(UpperBodyBreathPitch, 0.0f, 0.0f);
	if (BoundedDelta > 0.0f)
	{
		GuardArmBlend = FMath::FInterpTo(GuardArmBlend, (bIsGuarding || bIsLockedOn) ? 1.0f : 0.0f, BoundedDelta, 8.0f);
	}

	UpdateFacialAnimation(DeltaSeconds);
}

void UAshboundAnimInstance::PlayDialogueLipSync(const TArray<float>& AmpCurve, const TArray<float>& BrightCurve, float SampleFPS, float DurationSec, FRotator BaseHeadLook)
{
	LipAmpCurve = AmpCurve;
	LipBrightCurve = BrightCurve;
	LipSampleFPS = FMath::Max(1.0f, SampleFPS);
	LipSyncDuration = FMath::Max(0.05f, DurationSec);
	LipSyncElapsed = 0.0f;
	if (!bCutsceneGazeActive)
	{
		TargetHeadLook = BaseHeadLook;
	}
	bLipSyncActive = (LipAmpCurve.Num() > 0);
	bManualFacePreview = false;
}

void UAshboundAnimInstance::StopDialogueLipSync()
{
	bLipSyncActive = false;
	bCutsceneGazeActive = false;
	bManualFacePreview = false;
	LipSyncElapsed = 0.0f;
	LipAmpCurve.Reset();
	LipBrightCurve.Reset();
	TargetHeadLook = FRotator::ZeroRotator;
}

void UAshboundAnimInstance::SetCutsceneListening(bool bActive, FRotator LookRot)
{
	bCutsceneListening = bActive;
	SavedListeningHeadLook = bActive ? LookRot : FRotator::ZeroRotator;
	if (!bLipSyncActive && !bCutsceneGazeActive)
	{
		TargetHeadLook = SavedListeningHeadLook;
	}
}

void UAshboundAnimInstance::SetCutsceneGazeTarget(bool bActive, FRotator CompSpaceHeadDelta, bool bSnapImmediate)
{
	bCutsceneGazeActive = bActive;
	if (bActive)
	{
		TargetHeadLook = CompSpaceHeadDelta;
		if (bSnapImmediate)
		{
			FaceHeadRot = CompSpaceHeadDelta;
		}
	}
	else
	{
		TargetHeadLook = bCutsceneListening ? SavedListeningHeadLook : FRotator::ZeroRotator;
	}
}

void UAshboundAnimInstance::SetManualFacePreview(bool bEnable, float OpenAlpha, float WideAlpha, float BlinkAlpha)
{
	bManualFacePreview = bEnable;
	ManualOpenAlpha = FMath::Clamp(OpenAlpha, 0.0f, 1.0f);
	ManualWideAlpha = FMath::Clamp(WideAlpha, 0.0f, 1.0f);
	ManualBlinkAlpha = FMath::Clamp(BlinkAlpha, 0.0f, 1.0f);
}

void UAshboundAnimInstance::UpdateFacialAnimation(float DeltaSeconds)
{
	const float SafeDelta = FMath::Max(DeltaSeconds, 0.0f);
	const float Dt = FMath::Clamp(SafeDelta, 0.001f, 0.1f);
	float RawAmp = 0.0f;
	float RawBright = 0.25f;
	float ForcedBlink = 0.0f;

	if (bManualFacePreview)
	{
		RawAmp = ManualOpenAlpha;
		RawBright = ManualWideAlpha;
		ForcedBlink = ManualBlinkAlpha;
	}
	else if (bLipSyncActive)
	{
		LipSyncElapsed += SafeDelta;
		if (LipSyncElapsed >= LipSyncDuration)
		{
			bLipSyncActive = false;
		}
		else if (LipAmpCurve.Num() > 0)
		{
			const float FIdx = LipSyncElapsed * LipSampleFPS;
			const int32 I0 = FMath::Clamp(FMath::FloorToInt(FIdx), 0, LipAmpCurve.Num() - 1);
			const int32 I1 = FMath::Clamp(I0 + 1, 0, LipAmpCurve.Num() - 1);
			const float Frac = FMath::Clamp(FIdx - static_cast<float>(I0), 0.0f, 1.0f);
			RawAmp = FMath::Clamp(FMath::Lerp(LipAmpCurve[I0], LipAmpCurve[I1], Frac), 0.0f, 1.0f);
			if (LipBrightCurve.IsValidIndex(I0) && LipBrightCurve.IsValidIndex(I1))
			{
				RawBright = FMath::Clamp(FMath::Lerp(LipBrightCurve[I0], LipBrightCurve[I1], Frac), 0.0f, 1.0f);
			}
		}
	}

	const bool bShouldDrive = bManualFacePreview || bLipSyncActive || bCutsceneListening || bCutsceneGazeActive || SmoothLipAmp > 0.015f;
	bEnableFaceAnim = bShouldDrive && !bIsDead && !bIsBossOwner;
	if (!bEnableFaceAnim)
	{
		static const FRotator NeutralHeadCompRot = FRotationMatrix::MakeFromYX(FVector(0.0f, 1.0f, 0.0f), FVector(0.0f, 0.0f, 1.0f)).Rotator();
		CurrentLipAmp = 0.0f;
		SmoothLipAmp = 0.0f;
		FaceJawRot = FRotator::ZeroRotator;
		FaceLipLowerLoc = FVector::ZeroVector;
		FaceLipCornerLLoc = FVector::ZeroVector;
		FaceLipCornerRLoc = FVector::ZeroVector;
		FaceBrowLRot = FRotator::ZeroRotator;
		FaceBrowRRot = FRotator::ZeroRotator;
		FaceBlinkRot = FRotator::ZeroRotator;
		FaceHeadRot = NeutralHeadCompRot;
		return;
	}

	const float AmpRate = (RawAmp > SmoothLipAmp) ? 26.0f : 15.0f;
	SmoothLipAmp = FMath::FInterpTo(SmoothLipAmp, RawAmp, Dt, AmpRate);
	SmoothLipBright = FMath::FInterpTo(SmoothLipBright, RawBright, Dt, 16.0f);
	CurrentLipAmp = SmoothLipAmp;

	// Natural blinking cycle (every ~2.6..4.8s, quick 0.16s lid close-open).
	float BlinkAlpha = ForcedBlink;
	if (!bManualFacePreview)
	{
		if (BlinkTimer >= 0.0f)
		{
			BlinkTimer += Dt;
			constexpr float BlinkDur = 0.16f;
			if (BlinkTimer >= BlinkDur)
			{
				BlinkTimer = -1.0f;
				BlinkCooldown = FMath::FRandRange(2.5f, 4.6f);
			}
			else
			{
				BlinkAlpha = FMath::Sin((BlinkTimer / BlinkDur) * PI);
			}
		}
		else
		{
			BlinkCooldown -= Dt;
			if (BlinkCooldown <= 0.0f)
			{
				BlinkTimer = 0.0f;
			}
		}
	}

	// Jaw rotation around local X (Roll in FRotator). Positive Roll opens jaw downward on Paragon Greystone & Kwang!
	const float JawDeg = SmoothLipAmp * JawMaxAngleDeg * JawOpenSign;
	FaceJawRot = FRotator(0.0f, 0.0f, JawDeg);

	// Subtle lip stretch/pout letting Paragon's artist-rigged C_jaw weights carry the lower lip cleanly.
	const float WideOffset = (SmoothLipBright - 0.35f) * SmoothLipAmp * 0.28f;
	FaceLipLowerLoc = FVector(0.0f, 0.0f, -SmoothLipAmp * 0.08f);
	FaceLipCornerLLoc = FVector(WideOffset, 0.0f, -SmoothLipAmp * 0.06f);
	FaceLipCornerRLoc = FVector(-WideOffset, 0.0f, -SmoothLipAmp * 0.06f);

	// Subtle determined brow angle (keeps eyes wide & crisp — never forces a squint!).
	const float BrowStress = SmoothLipAmp * 3.4f + (bCutsceneListening ? 1.2f : 0.0f);
	FaceBrowLRot = FRotator(0.0f, -BrowStress * 0.25f, BrowStress * 0.35f);
	FaceBrowRRot = FRotator(0.0f, BrowStress * 0.25f, BrowStress * 0.35f);

	// Upper eyelid close rotation around local X (Roll) — strictly active during natural blink cycles!
	FaceBlinkRot = FRotator(0.0f, 0.0f, BlinkAlpha * 28.0f * JawOpenSign);

	// Canonical component-space upright forward pose for Paragon Greystone & Kwang heads (+Y nose, +X up).
	static const FRotator NeutralHeadCompRot = FRotationMatrix::MakeFromYX(FVector(0.0f, 1.0f, 0.0f), FVector(0.0f, 0.0f, 1.0f)).Rotator();

	if (bCutsceneGazeActive)
	{
		if (SafeDelta > 0.0f)
		{
			FaceHeadRot = FMath::RInterpTo(FaceHeadRot, TargetHeadLook, Dt, 12.0f);
		}
	}
	else if (bCutsceneListening || bManualFacePreview)
	{
		const FRotator DesiredHead = TargetHeadLook.IsNearlyZero() ? NeutralHeadCompRot : TargetHeadLook;
		if (SafeDelta > 0.0f)
		{
			FaceHeadRot = FMath::RInterpTo(FaceHeadRot, DesiredHead, Dt, 8.0f);
		}
	}
	else
	{
		FaceHeadRot = NeutralHeadCompRot;
	}
}

void UAshboundAnimInstance::UpdateFootIKGameThread(float DeltaSeconds)
{
	if (!CachedCharacter)
	{
		CacheOwnerReferences();
		if (!CachedCharacter)
		{
			return;
		}
	}
	// Live dual-foot ground-trace Foot IK solver executed safely on the game thread!
	USkeletalMeshComponent* SkelMesh = CachedCharacter->GetMesh();
	UWorld* World = CachedCharacter->GetWorld();
	const bool bAirNow = CachedMovement ? CachedMovement->IsFalling() : false;
	const bool bDeadNow = CachedCombatState && CachedCombatState->HasTag(AshboundTags::Status_Dead);
	const bool bRolling = CachedCombatState && CachedCombatState->HasTag(AshboundTags::Action_Dodging);
	const bool bAttacking = CachedCombatState && CachedCombatState->HasTag(AshboundTags::Action_Attacking);
	const float Speed2DNow = CachedCharacter->GetVelocity().Size2D();
	bEnableFootIK = SkelMesh && World && !bAirNow && !bDeadNow && !bRolling && !bAttacking && !bIsBossOwner && Speed2DNow < 30.0f;
	const float InterpSpd = FMath::Max(DeltaSeconds, 0.001f);
	if (bEnableFootIK && SkelMesh->DoesSocketExist(TEXT("foot_l")) && SkelMesh->DoesSocketExist(TEXT("foot_r")))
	{
		const float ActorBottomZ = CachedCharacter->GetActorLocation().Z + BaseMeshRelZ;
		FCollisionQueryParams IKParams(SCENE_QUERY_STAT(AshboundFootIK), false, CachedCharacter);
		auto TraceFoot = [&](FName BoneName, float& OutZ, FRotator& OutRot) -> bool
		{
			const FVector FootWorld = SkelMesh->GetSocketLocation(BoneName);
			const FVector Start(FootWorld.X, FootWorld.Y, FootWorld.Z + 48.0f);
			const FVector End(FootWorld.X, FootWorld.Y, ActorBottomZ - 36.0f);
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, IKParams))
			{
				OutZ = FMath::Clamp(Hit.ImpactPoint.Z - ActorBottomZ, -18.0f, 14.0f);
				const FVector N = Hit.ImpactNormal;
				OutRot = FRotator(
					FMath::Clamp(-FMath::RadiansToDegrees(FMath::Atan2(N.X, FMath::Max(0.1f, N.Z))), -25.0f, 25.0f),
					0.0f,
					FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(N.Y, FMath::Max(0.1f, N.Z))), -25.0f, 25.0f));
				return true;
			}
			return false;
		};
		float TargetL = 0.0f, TargetR = 0.0f;
		FRotator RotL = FRotator::ZeroRotator, RotR = FRotator::ZeroRotator;
		const bool bHitL = TraceFoot(TEXT("foot_l"), TargetL, RotL);
		const bool bHitR = TraceFoot(TEXT("foot_r"), TargetR, RotR);
		const float TargetPelvis = (bHitL && bHitR) ? FMath::Clamp(FMath::Min(TargetL, TargetR), -12.0f, 6.0f) : 0.0f;
		LeftFootEffectorZ = FMath::FInterpTo(LeftFootEffectorZ, bHitL ? (TargetL - TargetPelvis) : 0.0f, InterpSpd, 14.0f);
		RightFootEffectorZ = FMath::FInterpTo(RightFootEffectorZ, bHitR ? (TargetR - TargetPelvis) : 0.0f, InterpSpd, 14.0f);
		// Convert pure-vertical component-space offset into each foot bone's local space (zero XY snap!)
		const FQuat FootLQuat = SkelMesh->GetSocketTransform(TEXT("foot_l"), RTS_Component).GetRotation();
		const FQuat FootRQuat = SkelMesh->GetSocketTransform(TEXT("foot_r"), RTS_Component).GetRotation();
		LeftFootEffectorLoc = FootLQuat.UnrotateVector(FVector(0.0f, 0.0f, LeftFootEffectorZ));
		RightFootEffectorLoc = FootRQuat.UnrotateVector(FVector(0.0f, 0.0f, RightFootEffectorZ));
		PelvisOffsetZ = FMath::FInterpTo(PelvisOffsetZ, TargetPelvis, InterpSpd, 12.0f);
		LeftFootRot = FMath::RInterpTo(LeftFootRot, RotL, InterpSpd, 12.0f);
		RightFootRot = FMath::RInterpTo(RightFootRot, RotR, InterpSpd, 12.0f);
		if (bCapturedBaseMeshZ)
		{
			FVector Rel = SkelMesh->GetRelativeLocation();
			Rel.Z = BaseMeshRelZ + PelvisOffsetZ;
			SkelMesh->SetRelativeLocation(Rel);
		}
	}
	else
	{
		LeftFootEffectorZ = FMath::FInterpTo(LeftFootEffectorZ, 0.0f, InterpSpd, 10.0f);
		RightFootEffectorZ = FMath::FInterpTo(RightFootEffectorZ, 0.0f, InterpSpd, 10.0f);
		LeftFootEffectorLoc = FMath::VInterpTo(LeftFootEffectorLoc, FVector(0.0f, 0.0f, LeftFootEffectorZ), InterpSpd, 14.0f);
		RightFootEffectorLoc = FMath::VInterpTo(RightFootEffectorLoc, FVector(0.0f, 0.0f, RightFootEffectorZ), InterpSpd, 14.0f);
		PelvisOffsetZ = FMath::FInterpTo(PelvisOffsetZ, 0.0f, InterpSpd, 10.0f);
		LeftFootRot = FMath::RInterpTo(LeftFootRot, FRotator::ZeroRotator, InterpSpd, 10.0f);
		RightFootRot = FMath::RInterpTo(RightFootRot, FRotator::ZeroRotator, InterpSpd, 10.0f);
		if (bCapturedBaseMeshZ && !bIsBossOwner && !bDeadNow && SkelMesh)
		{
			FVector Rel = SkelMesh->GetRelativeLocation();
			Rel.Z = BaseMeshRelZ + PelvisOffsetZ;
			SkelMesh->SetRelativeLocation(Rel);
		}
	}
}
