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
	else
	{
		ActiveCombatTags.Reset();
		bIsLockedOn = false;
		bIsGuarding = false;
		bIsPostureBroken = false;
		bIsHealing = false;
		bIsDead = false;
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

void UAshboundAnimInstance::SetMountedPoseState(bool bMounted, float SpeedNorm, float BankRollDeg, float LeanPitchDeg, float BobZ, bool bSuppressRightArm)
{
	bIsMounted = bMounted;
	if (!bMounted)
	{
		RiderPelvisOffset = FVector::ZeroVector;
		RiderThighLRot = RiderThighRRot = FRotator::ZeroRotator;
		RiderCalfLRot = RiderCalfRRot = FRotator::ZeroRotator;
		RiderFootLRot = RiderFootRRot = FRotator::ZeroRotator;
		RiderSpineRot = FRotator::ZeroRotator;
		RiderUpperArmLRot = RiderLowerArmLRot = FRotator::ZeroRotator;
		RiderUpperArmRRot = RiderLowerArmRRot = FRotator::ZeroRotator;
		return;
	}

	// Greystone Component Space axes (from our exact skeleton dump):
	//   +X = Character LEFT   (-X = Character RIGHT)
	//   +Y = Character FORWARD
	//   +Z = Character UP
	// Note: In UE FQuat(Axis, Rad), left-handed rotation around +X tilts +Z -> -Y and -Z -> +Y (i.e. +theta swings leg FORWARD and leans torso BACK!).
	//       Verify visually from FRONT/SIDE/BACK screenshots and adjust signs/angles if needed!
	const FVector AxisX(1.0f, 0.0f, 0.0f);
	const FVector AxisY(0.0f, 1.0f, 0.0f);
	const FVector AxisZ(0.0f, 0.0f, 1.0f);
	const auto QDeg = [](const FVector& A, float Deg) { return FQuat(A, FMath::DegreesToRadians(Deg)); };

	// Seat pelvis firmly down into leather war saddle + gentle gait bounce
	RiderPelvisOffset = FVector(0.0f, -1.0f, -13.5f + FMath::Clamp(BobZ, -8.0f, 8.0f));

	// Spread thighs wide around horse barrel (abduct around +Y) & swing thighs FORWARD (+X rot)
	const FQuat ThighLQ = QDeg(AxisZ,  16.0f) * QDeg(AxisY, -38.0f) * QDeg(AxisX, 64.0f);
	const FQuat ThighRQ = QDeg(AxisZ, -16.0f) * QDeg(AxisY,  38.0f) * QDeg(AxisX, 64.0f);
	RiderThighLRot = ThighLQ.Rotator();
	RiderThighRRot = ThighRQ.Rotator();

	// Bend knees sharply downward & slot boots right inside stirrup irons!
	const FQuat CalfLQ = QDeg(AxisY,  10.0f) * QDeg(AxisX, -64.0f);
	const FQuat CalfRQ = QDeg(AxisY, -10.0f) * QDeg(AxisX, -64.0f);
	RiderCalfLRot = CalfLQ.Rotator();
	RiderCalfRRot = CalfRQ.Rotator();

	// Keep boots level inside stirrups (slight heel-down equestrian posture)
	RiderFootLRot = QDeg(AxisX, 18.0f).Rotator();
	RiderFootRRot = QDeg(AxisX, 18.0f).Rotator();

	// Forward athletic lean during gallop + subtle banking into turns!
	const float Lean = FMath::Clamp(10.0f + LeanPitchDeg, 0.0f, 32.0f);
	const float Bank = FMath::Clamp(BankRollDeg * 0.45f, -10.0f, 10.0f);
	RiderSpineRot = (QDeg(AxisY, Bank) * QDeg(AxisX, -Lean)).Rotator();

	// Left hand forward holding leather reins!
	RiderUpperArmLRot = (QDeg(AxisY, -18.0f) * QDeg(AxisX, 42.0f)).Rotator();
	RiderLowerArmLRot = (QDeg(AxisX, 34.0f)).Rotator();

	// Right arm poised gripping weapon (releases cleanly when playing LMB/RMB slash montage!)
	if (bSuppressRightArm)
	{
		RiderUpperArmRRot = FRotator::ZeroRotator;
		RiderLowerArmRRot = FRotator::ZeroRotator;
	}
	else
	{
		RiderUpperArmRRot = (QDeg(AxisY, 24.0f) * QDeg(AxisX, 10.0f)).Rotator();
		RiderLowerArmRRot = (QDeg(AxisX, 16.0f)).Rotator();
	}
	(void)SpeedNorm;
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
	bPerfClipActive = false;
	bPerfFrozen = false;
	bLipSyncActive = (LipAmpCurve.Num() > 0);
	bManualFacePreview = false;
}

void UAshboundAnimInstance::PlayDialoguePerformance(const FFacePerformanceClip& Clip)
{
	if (!Clip.IsValid())
	{
		return;
	}
	ActivePerfClip = Clip;
	LipSampleFPS = FMath::Max(1.0f, Clip.SampleFPS);
	LipSyncDuration = FMath::Max(0.05f, Clip.DurationSec);
	LipSyncElapsed = 0.0f;
	bPerfClipActive = true;
	bPerfFrozen = false;
	bLipSyncActive = true;
	bManualFacePreview = false;
}

void UAshboundAnimInstance::SetDebugPerformanceTime(const FFacePerformanceClip& Clip, float TimeSec)
{
	if (!Clip.IsValid())
	{
		return;
	}
	ActivePerfClip = Clip;
	LipSampleFPS = FMath::Max(1.0f, Clip.SampleFPS);
	LipSyncDuration = FMath::Max(0.05f, Clip.DurationSec);
	LipSyncElapsed = FMath::Clamp(TimeSec, 0.0f, LipSyncDuration);
	bPerfClipActive = true;
	bPerfFrozen = true;
	bLipSyncActive = true;
	bManualFacePreview = false;
}

void UAshboundAnimInstance::StopDialogueLipSync()
{
	bLipSyncActive = false;
	bPerfClipActive = false;
	bPerfFrozen = false;
	bCutsceneGazeActive = false;
	bCutsceneReactionCueActive = false;
	bManualFacePreview = false;
	LipSyncElapsed = 0.0f;
	LipAmpCurve.Reset();
	LipBrightCurve.Reset();
	ActivePerfClip = FFacePerformanceClip();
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

void UAshboundAnimInstance::SetCutsceneReactionCue(float StartNorm, float DurationSec, float NodDeg, float TiltDeg, float EyeYawDeg, float HeadYawDeg)
{
	bCutsceneReactionCueActive = true;
	CutsceneReactionStartSec = FMath::Clamp(StartNorm, 0.0f, 0.92f) * LipSyncDuration;
	CutsceneReactionDurationSec = FMath::Clamp(DurationSec, 0.20f, 1.35f);
	CutsceneReactionNodDeg = FMath::Clamp(NodDeg, -4.0f, 4.0f);
	CutsceneReactionTiltDeg = FMath::Clamp(TiltDeg, -3.0f, 3.0f);
	CutsceneReactionEyeYawDeg = FMath::Clamp(EyeYawDeg, -5.0f, 5.0f);
	CutsceneReactionHeadYawDeg = FMath::Clamp(HeadYawDeg, -5.0f, 5.0f);
}

void UAshboundAnimInstance::SetManualFacePreview(bool bEnable, float OpenAlpha, float WideAlpha, float BlinkAlpha)
{
	bManualFacePreview = bEnable;
	ManualOpenAlpha = FMath::Clamp(OpenAlpha, 0.0f, 1.0f);
	ManualWideAlpha = FMath::Clamp(WideAlpha, 0.0f, 1.0f);
	ManualBlinkAlpha = FMath::Clamp(BlinkAlpha, 0.0f, 1.0f);
}

void UAshboundAnimInstance::ResetFaceOutputs()
{
	static const FRotator NeutralHeadCompRot = FRotationMatrix::MakeFromYX(FVector(0.0f, 1.0f, 0.0f), FVector(0.0f, 0.0f, 1.0f)).Rotator();
	CurrentLipAmp = 0.0f;
	SmoothLipAmp = 0.0f;
	CurEyeYaw = 0.0f;
	CurEyePitch = 0.0f;
	FaceJawRot = FRotator::ZeroRotator;
	FaceLipUpperMidLoc = FVector::ZeroVector;
	FaceLipUpperOuterLLoc = FVector::ZeroVector;
	FaceLipUpperOuterRLoc = FVector::ZeroVector;
	FaceLipLowerLoc = FVector::ZeroVector;
	FaceLipLowerOuterLLoc = FVector::ZeroVector;
	FaceLipLowerOuterRLoc = FVector::ZeroVector;
	FaceLipCornerLLoc = FVector::ZeroVector;
	FaceLipCornerRLoc = FVector::ZeroVector;
	FaceTongueLoc = FVector::ZeroVector;
	FaceBrowCenterLoc = FVector::ZeroVector;
	FaceBrowLLoc = FVector::ZeroVector;
	FaceBrowRLoc = FVector::ZeroVector;
	FaceBrowOuterLLoc = FVector::ZeroVector;
	FaceBrowOuterRLoc = FVector::ZeroVector;
	FaceCheekLLoc = FVector::ZeroVector;
	FaceCheekRLoc = FVector::ZeroVector;
	FaceNoseBridgeLoc = FVector::ZeroVector;
	FaceEyeLRot = FRotator::ZeroRotator;
	FaceEyeRRot = FRotator::ZeroRotator;
	FaceBlinkRot = FRotator::ZeroRotator;
	FaceLidLowerRot = FRotator::ZeroRotator;
	FaceHeadRot = NeutralHeadCompRot;
}

void UAshboundAnimInstance::UpdateFacialAnimation(float DeltaSeconds)
{
	static const FRotator NeutralHeadCompRot = FRotationMatrix::MakeFromYX(FVector(0.0f, 1.0f, 0.0f), FVector(0.0f, 0.0f, 1.0f)).Rotator();
	const float SafeDelta = FMath::Max(DeltaSeconds, 0.0f);
	const float Dt = FMath::Clamp(SafeDelta, 0.0f, 0.1f);

	const bool bShouldDrive = bManualFacePreview || bLipSyncActive || bCutsceneListening || bCutsceneGazeActive || SmoothLipAmp > 0.015f;
	bEnableFaceAnim = bShouldDrive && !bIsDead && !bIsBossOwner;
	if (!bEnableFaceAnim)
	{
		ResetFaceOutputs();
		return;
	}

	auto SampleCurve = [](const TArray<float>& Arr, float FIdx, float Fallback = 0.0f) -> float
	{
		if (Arr.IsEmpty()) { return Fallback; }
		const int32 I0 = FMath::Clamp(FMath::FloorToInt(FIdx), 0, Arr.Num() - 1);
		const int32 I1 = FMath::Clamp(I0 + 1, 0, Arr.Num() - 1);
		const float Frac = FMath::Clamp(FIdx - static_cast<float>(I0), 0.0f, 1.0f);
		return FMath::Lerp(Arr[I0], Arr[I1], Frac);
	};

	float Jaw = 0.0f, Pucker = 0.0f, Wide = 0.0f, Close = 0.0f, FV = 0.0f, Upper = 0.0f, Tongue = 0.0f;
	float BrowRaise = 0.0f, BrowFurrow = 0.0f, Squint = 0.18f;
	float EyeYawNorm = 0.0f, EyePitchNorm = 0.0f, BlinkAlpha = 0.0f;
	float HeadNodNorm = 0.0f, HeadTiltNorm = 0.0f, HeadYawNorm = 0.0f;

	if (bManualFacePreview)
	{
		Jaw = ManualOpenAlpha;
		Wide = ManualWideAlpha;
		BlinkAlpha = ManualBlinkAlpha;
		Squint = 0.25f;
		BrowFurrow = ManualOpenAlpha * 0.4f;
	}
	else if (bPerfClipActive && ActivePerfClip.IsValid())
	{
		if (!bPerfFrozen)
		{
			LipSyncElapsed += SafeDelta;
			if (LipSyncElapsed >= LipSyncDuration)
			{
				bLipSyncActive = false;
				bPerfClipActive = false;
			}
		}
		const float FIdx = FMath::Clamp(LipSyncElapsed, 0.0f, LipSyncDuration) * LipSampleFPS;
		Jaw          = FMath::Clamp(SampleCurve(ActivePerfClip.Jaw, FIdx), 0.0f, 1.0f);
		Pucker       = FMath::Clamp(SampleCurve(ActivePerfClip.Pucker, FIdx), 0.0f, 1.0f);
		Wide         = FMath::Clamp(SampleCurve(ActivePerfClip.Wide, FIdx), 0.0f, 1.0f);
		Close        = FMath::Clamp(SampleCurve(ActivePerfClip.Close, FIdx), 0.0f, 1.0f);
		FV           = FMath::Clamp(SampleCurve(ActivePerfClip.FV, FIdx), 0.0f, 1.0f);
		Upper        = FMath::Clamp(SampleCurve(ActivePerfClip.Upper, FIdx), 0.0f, 1.0f);
		Tongue       = FMath::Clamp(SampleCurve(ActivePerfClip.Tongue, FIdx), 0.0f, 1.0f);
		BrowRaise    = FMath::Clamp(SampleCurve(ActivePerfClip.BrowRaise, FIdx), 0.0f, 1.0f);
		BrowFurrow   = FMath::Clamp(SampleCurve(ActivePerfClip.BrowFurrow, FIdx), 0.0f, 1.0f);
		Squint       = FMath::Clamp(SampleCurve(ActivePerfClip.Squint, FIdx, 0.20f), 0.0f, 1.0f);
		EyeYawNorm   = FMath::Clamp(SampleCurve(ActivePerfClip.EyeYaw, FIdx), -1.0f, 1.0f);
		EyePitchNorm = FMath::Clamp(SampleCurve(ActivePerfClip.EyePitch, FIdx), -1.0f, 1.0f);
		BlinkAlpha   = FMath::Clamp(SampleCurve(ActivePerfClip.Blink, FIdx), 0.0f, 1.0f);
		HeadNodNorm  = FMath::Clamp(SampleCurve(ActivePerfClip.HeadNod, FIdx), -1.0f, 1.0f);
		HeadTiltNorm = FMath::Clamp(SampleCurve(ActivePerfClip.HeadTilt, FIdx), -1.0f, 1.0f);
		HeadYawNorm  = FMath::Clamp(SampleCurve(ActivePerfClip.HeadYaw, FIdx), -1.0f, 1.0f);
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
			Jaw = FMath::Clamp(SampleCurve(LipAmpCurve, FIdx), 0.0f, 1.0f);
			const float Bright = FMath::Clamp(SampleCurve(LipBrightCurve, FIdx, 0.25f), 0.0f, 1.0f);
			Wide = FMath::Clamp((Bright - 0.30f) * 1.4f, 0.0f, 1.0f) * Jaw;
			Pucker = FMath::Clamp((0.35f - Bright) * 1.5f, 0.0f, 1.0f) * Jaw;
			Upper = Jaw * 0.45f;
			BrowFurrow = Jaw * 0.35f;
			Squint = 0.24f + Jaw * 0.22f;
		}
	}

	// Keep procedural life layered over authored dialogue performances. The old branch
	// disabled all idle gaze/blink/head motion whenever a performance clip was active,
	// leaving any flat channels in the clip looking fixed and mechanical.
	if (!bManualFacePreview && !bPerfFrozen)
	{
		float ProceduralBlink = 0.0f;
		if (BlinkTimer >= 0.0f)
		{
			BlinkTimer += Dt;
			constexpr float CloseDur = 0.075f;
			constexpr float OpenDur = 0.125f;
			if (BlinkTimer >= CloseDur + OpenDur)
			{
				BlinkTimer = -1.0f;
				BlinkCooldown = FMath::FRandRange(2.4f, 4.4f);
			}
			else if (BlinkTimer < CloseDur)
			{
				ProceduralBlink = FMath::Sin((BlinkTimer / CloseDur) * (PI * 0.5f));
			}
			else
			{
				ProceduralBlink = FMath::Cos(((BlinkTimer - CloseDur) / OpenDur) * (PI * 0.5f));
			}
		}
		else
		{
			BlinkCooldown -= Dt;
			if (BlinkCooldown <= 0.0f) { BlinkTimer = 0.0f; }
		}
		BlinkAlpha = FMath::Max(BlinkAlpha, ProceduralBlink);

		IdleSaccadeCooldown -= Dt;
		if (IdleSaccadeCooldown <= 0.0f)
		{
			IdleEyeYaw = FMath::FRandRange(-0.34f, 0.34f);
			IdleEyePitch = FMath::FRandRange(-0.16f, 0.16f);
			IdleSaccadeCooldown = FMath::FRandRange(1.25f, 2.8f);
		}
		const float GazeLayer = bPerfClipActive ? 0.42f : 1.0f;
		EyeYawNorm = FMath::Clamp(EyeYawNorm + IdleEyeYaw * GazeLayer, -1.0f, 1.0f);
		EyePitchNorm = FMath::Clamp(EyePitchNorm + IdleEyePitch * GazeLayer, -1.0f, 1.0f);
		Squint = FMath::Max(Squint, 0.18f + 0.05f * FMath::Sin(BreathClock * 1.3f));

		// Subtle breath and listening motion stays additive to authored performance curves.
		const float HeadLayer = bPerfClipActive ? 0.38f : 1.0f;
		HeadNodNorm += HeadLayer * 0.18f * FMath::Sin(BreathClock * 1.7f);
		HeadTiltNorm += HeadLayer * 0.20f * FMath::Sin(BreathClock * 0.85f);
		HeadYawNorm += HeadLayer * 0.12f * FMath::Sin(BreathClock * 0.63f + 0.7f);

		// Cutscene glance beats make attention shifts readable in a close-up. The
		// eyes move first, then a smaller head follow/nod catches up beneath the clip.
		if (bCutsceneGazeActive)
		{
			if (CutsceneGlanceElapsed <= 0.0f)
			{
				CutsceneGlanceCooldown -= Dt;
				if (CutsceneGlanceCooldown <= 0.0f)
				{
					CutsceneGlanceElapsed = 0.0001f;
					CutsceneGlanceDuration = FMath::FRandRange(0.58f, 1.05f);
					CutsceneGlanceYaw = (FMath::FRand() < 0.5f ? -1.0f : 1.0f) * FMath::FRandRange(0.38f, 0.62f);
					CutsceneGlancePitch = FMath::FRandRange(-0.18f, 0.12f);
					CutsceneGlanceNod = FMath::FRandRange(-0.38f, 0.42f);
					CutsceneGlanceTilt = FMath::FRandRange(-0.34f, 0.34f);
				}
			}
			else
			{
				CutsceneGlanceElapsed += Dt;
				if (CutsceneGlanceElapsed >= CutsceneGlanceDuration)
				{
					CutsceneGlanceElapsed = 0.0f;
					CutsceneGlanceCooldown = FMath::FRandRange(1.35f, 2.65f);
				}
				else
				{
					const float Phase = FMath::Clamp(CutsceneGlanceElapsed / CutsceneGlanceDuration, 0.0f, 1.0f);
					const float Envelope = FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp(FMath::Min(Phase / 0.22f, (1.0f - Phase) / 0.28f), 0.0f, 1.0f), 1.6f);
					const float ClipBlend = bPerfClipActive ? 0.72f : 1.0f;
					EyeYawNorm = FMath::Clamp(EyeYawNorm + CutsceneGlanceYaw * Envelope * ClipBlend, -1.0f, 1.0f);
					EyePitchNorm = FMath::Clamp(EyePitchNorm + CutsceneGlancePitch * Envelope * ClipBlend, -1.0f, 1.0f);
					HeadYawNorm += CutsceneGlanceYaw * 0.55f * Envelope * ClipBlend;
					HeadNodNorm += CutsceneGlanceNod * Envelope * ClipBlend;
					HeadTiltNorm += CutsceneGlanceTilt * Envelope * ClipBlend;
				}
			}
		}
		if (bCutsceneReactionCueActive)
		{
			const float CueTime = LipSyncElapsed - CutsceneReactionStartSec;
			if (CueTime >= 0.0f && CueTime <= CutsceneReactionDurationSec)
			{
				const float Phase = CueTime / CutsceneReactionDurationSec;
				const float Envelope = FMath::Pow(FMath::Sin(PI * Phase), 1.15f);
				const float ClipBlend = bPerfClipActive ? 0.82f : 1.0f;
				EyeYawNorm = FMath::Clamp(EyeYawNorm + (CutsceneReactionEyeYawDeg / 11.5f) * Envelope * ClipBlend, -1.0f, 1.0f);
				HeadYawNorm += (CutsceneReactionHeadYawDeg / 4.5f) * Envelope * ClipBlend;
				HeadNodNorm += (CutsceneReactionNodDeg / 4.8f) * Envelope * ClipBlend;
				HeadTiltNorm += (CutsceneReactionTiltDeg / 3.8f) * Envelope * ClipBlend;
			}
			else if (CueTime > CutsceneReactionDurationSec)
			{
				bCutsceneReactionCueActive = false;
			}
		}
	}

	// Smooth jaw/lip energy readout (instant snap when frozen for deterministic visual inspection).
	if (bPerfFrozen || Dt <= 0.0f)
	{
		SmoothLipAmp = Jaw;
		CurEyeYaw = EyeYawNorm;
		CurEyePitch = EyePitchNorm;
	}
	else
	{
		SmoothLipAmp = FMath::FInterpTo(SmoothLipAmp, Jaw, Dt, 28.0f);
		CurEyeYaw = FMath::FInterpTo(CurEyeYaw, EyeYawNorm, Dt, 24.0f);
		CurEyePitch = FMath::FInterpTo(CurEyePitch, EyePitchNorm, Dt, 24.0f);
	}
	CurrentLipAmp = SmoothLipAmp;

	// 1. JAW (natural 0..10.8 deg max — bilabials M/B/P press completely shut!)
	const float EffJaw = FMath::Clamp(SmoothLipAmp * (1.0f - Close), 0.0f, 1.0f);
	FaceJawRot = FRotator(0.0f, 0.0f, EffJaw * JawMaxAngleDeg * JawOpenSign);

	// 2. FULL 8-BONE UPPER/LOWER/OUTER/CORNER LIPS + TONGUE (true viseme shapes in cm!)
	const float PuckerFwd = Pucker * 0.58f;
	const float SpreadX = (Wide * 0.52f) - (Pucker * 0.56f);
	FaceLipUpperMidLoc    = FVector(0.0f, PuckerFwd * 0.85f, Upper * 0.34f - Close * 0.28f + Pucker * 0.08f);
	FaceLipUpperOuterLLoc = FVector(-Pucker * 0.22f + Wide * 0.16f, PuckerFwd * 0.55f, Upper * 0.24f - Close * 0.20f);
	FaceLipUpperOuterRLoc = FVector( Pucker * 0.22f - Wide * 0.16f, PuckerFwd * 0.55f, Upper * 0.24f - Close * 0.20f);

	FaceLipLowerLoc       = FVector(0.0f, PuckerFwd * 0.80f - FV * 0.24f, Close * 0.32f + FV * 0.38f - EffJaw * 0.10f);
	FaceLipLowerOuterLLoc = FVector(-Pucker * 0.20f + Wide * 0.12f, PuckerFwd * 0.50f - FV * 0.14f, Close * 0.22f + FV * 0.24f);
	FaceLipLowerOuterRLoc = FVector( Pucker * 0.20f - Wide * 0.12f, PuckerFwd * 0.50f - FV * 0.14f, Close * 0.22f + FV * 0.24f);

	// Slight asymmetric corner tension on intense defiance lines for unmistakably human grit!
	const float ScornAsym = BrowFurrow * 0.08f;
	FaceLipCornerLLoc = FVector( SpreadX, PuckerFwd * 0.65f - Wide * 0.16f, -BrowFurrow * 0.12f + ScornAsym);
	FaceLipCornerRLoc = FVector(-SpreadX, PuckerFwd * 0.65f - Wide * 0.16f, -BrowFurrow * 0.12f - ScornAsym * 0.5f);
	FaceTongueLoc     = FVector(0.0f, Tongue * 0.22f, Tongue * 0.52f);

	// 3. FULL 5-BONE BROWS + CHEEKS + NOSE BRIDGE (emotional acting!)
	const float BrowLift = BrowRaise * 0.62f;
	const float Furrow = BrowFurrow * 0.52f;
	// Left/right brows pull slightly inward & down on furrow, subtly asymmetric on challenge!
	FaceBrowCenterLoc = FVector(0.0f, 0.0f, BrowLift * 0.72f - Furrow * 0.85f);
	FaceBrowLLoc      = FVector(-Furrow * 0.28f, 0.0f, BrowLift * 1.05f - Furrow * 0.75f + BrowRaise * 0.10f);
	FaceBrowRLoc      = FVector( Furrow * 0.28f, 0.0f, BrowLift * 0.90f - Furrow * 0.78f);
	FaceBrowOuterLLoc = FVector(0.0f, 0.0f, BrowLift * 0.68f - Furrow * 0.22f);
	FaceBrowOuterRLoc = FVector(0.0f, 0.0f, BrowLift * 0.58f - Furrow * 0.24f);

	const float CheekLift = Squint * 0.36f + Upper * 0.14f + FV * 0.08f;
	FaceCheekLLoc     = FVector(0.0f, 0.10f * CheekLift, CheekLift);
	FaceCheekRLoc     = FVector(0.0f, 0.10f * CheekLift, CheekLift);
	FaceNoseBridgeLoc = FVector(0.0f, 0.0f, BrowFurrow * 0.16f + Upper * 0.08f);

	// 4. LIVING EYEBALLS (micro-saccades + thoughtful pause glances + subtle convergence toward camera lens!)
	const float EyeDegYaw = CurEyeYaw * 11.5f * EyeYawSign;
	const float EyeDegPitch = CurEyePitch * 7.5f * EyePitchSign;
	FaceEyeLRot = FRotator(0.0f, EyeDegYaw - 0.8f * EyeYawSign, EyeDegPitch);
	FaceEyeRRot = FRotator(0.0f, EyeDegYaw + 0.8f * EyeYawSign, EyeDegPitch);

	// 5. UPPER & LOWER EYELIDS (choreographed blinks + relaxed lid weight + focused lower-lid squint!)
	// Note: slight resting upper-lid hooding (3..7 deg) kills the startled wide-eyed mannequin stare!
	const float UpperRelaxDeg = FMath::Lerp(5.5f, 1.5f, BrowRaise) + Squint * 4.5f;
	const float UpperBlinkDeg = FMath::Max(UpperRelaxDeg, BlinkAlpha * 30.0f);
	FaceBlinkRot = FRotator(0.0f, 0.0f, UpperBlinkDeg * JawOpenSign);
	FaceLidLowerRot = FRotator(0.0f, 0.0f, (Squint * 10.5f + BlinkAlpha * 5.0f) * LowerLidSquintSign);

	// 6. ORGANIC LIVING HEAD PROSODY (camera eye-line BASE + nods, questioning tilts, breath, eye-before-head lead!)
	const FRotator BaseHead = (bCutsceneGazeActive || !TargetHeadLook.IsNearlyZero()) ? TargetHeadLook : NeutralHeadCompRot;
	const float NodDeg = HeadNodNorm * 4.8f;    // positive nods chin slightly down on emphasis
	const float TiltDeg = HeadTiltNorm * 3.8f;  // subtle questioning/contempt tilt
	const float YawLagDeg = HeadYawNorm * 4.5f; // gentle follow behind eyes
	// Apply organic prosody directly in Component Space around the camera eye-line!
	const FQuat BaseQ(BaseHead);
	const FQuat DeltaYawQ(FVector::UpVector, FMath::DegreesToRadians(YawLagDeg));
	const FVector LocalRight = BaseQ.RotateVector(FVector::RightVector).GetSafeNormal();
	const FVector LocalFwd = BaseQ.RotateVector(FVector::ForwardVector).GetSafeNormal();
	const FQuat DeltaPitchQ(LocalRight, FMath::DegreesToRadians(NodDeg));
	const FQuat DeltaRollQ(LocalFwd, FMath::DegreesToRadians(TiltDeg));
	const FRotator DesiredHead = (DeltaRollQ * DeltaPitchQ * DeltaYawQ * BaseQ).Rotator();

	if (bPerfFrozen || Dt <= 0.0f)
	{
		FaceHeadRot = DesiredHead;
	}
	else if (bCutsceneGazeActive)
	{
		FaceHeadRot = FMath::RInterpTo(FaceHeadRot, DesiredHead, Dt, 10.5f);
	}
	else if (bCutsceneListening || bManualFacePreview)
	{
		FaceHeadRot = FMath::RInterpTo(FaceHeadRot, DesiredHead, Dt, 7.5f);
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
	const bool bMontageNow = IsAnyMontagePlaying();
	const float Speed2DNow = CachedCharacter->GetVelocity().Size2D();
	const float InterpSpd = FMath::IsFinite(DeltaSeconds) ? FMath::Clamp(DeltaSeconds, 0.0f, 0.1f) : 0.0f;
	const bool bCanTraceFootIK = !bIsMounted && SkelMesh && World && !bAirNow && !bDeadNow && !bRolling && !bAttacking && !bMontageNow && !bIsBossOwner
		&& FMath::IsFinite(Speed2DNow) && Speed2DNow < 30.0f
		&& SkelMesh->DoesSocketExist(TEXT("foot_l")) && SkelMesh->DoesSocketExist(TEXT("foot_r"));

	bool bHitL = false;
	bool bHitR = false;
	float TargetL = 0.0f;
	float TargetR = 0.0f;
	FRotator RotL = FRotator::ZeroRotator;
	FRotator RotR = FRotator::ZeroRotator;

	if (bCanTraceFootIK)
	{
		const float ActorBottomZ = CachedCharacter->GetActorLocation().Z + BaseMeshRelZ;
		if (FMath::IsFinite(ActorBottomZ))
		{
			FCollisionQueryParams IKParams(SCENE_QUERY_STAT(AshboundFootIK), false, CachedCharacter);
			auto TraceFoot = [&](FName BoneName, float& OutZ, FRotator& OutRot) -> bool
			{
				const FVector FootWorld = SkelMesh->GetSocketLocation(BoneName);
				if (FootWorld.ContainsNaN())
				{
					return false;
				}
				const FVector Start(FootWorld.X, FootWorld.Y, FootWorld.Z + 36.0f);
				const FVector End(FootWorld.X, FootWorld.Y, ActorBottomZ - 36.0f);
				FHitResult Hit;
				if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, IKParams) && Hit.bBlockingHit)
				{
					if (Hit.ImpactPoint.ContainsNaN() || Hit.ImpactNormal.ContainsNaN())
					{
						return false;
					}
					const float RawZ = Hit.ImpactPoint.Z - ActorBottomZ;
					const FVector N = Hit.ImpactNormal.GetSafeNormal();
					if (!FMath::IsFinite(RawZ) || N.IsNearlyZero() || N.ContainsNaN() || N.Z < 0.25f)
					{
						return false;
					}
					OutZ = FMath::Clamp(RawZ, -18.0f, 14.0f);
					OutRot = FRotator(
						FMath::Clamp(-FMath::RadiansToDegrees(FMath::Atan2(N.X, FMath::Max(0.1f, N.Z))), -25.0f, 25.0f),
						0.0f,
						FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(N.Y, FMath::Max(0.1f, N.Z))), -25.0f, 25.0f));
					if (OutRot.ContainsNaN())
					{
						OutRot = FRotator::ZeroRotator;
					}
					return true;
				}
				return false;
			};

			bHitL = TraceFoot(TEXT("foot_l"), TargetL, RotL);
			bHitR = TraceFoot(TEXT("foot_r"), TargetR, RotR);
		}
	}

	// Keep authored AAA idle stance untouched on flat surfaces; only engage TwoBoneIK on real slopes/steps.
	const bool bNeedsSlopeIK = (bHitL || bHitR)
		&& (FMath::Abs(TargetL) >= 1.5f || FMath::Abs(TargetR) >= 1.5f || FMath::Abs(TargetL - TargetR) >= 1.5f);
	bEnableFootIK = bCanTraceFootIK && bNeedsSlopeIK;

	auto IsVecFinite = [](const FVector& V) -> bool
	{
		return FMath::IsFinite(V.X) && FMath::IsFinite(V.Y) && FMath::IsFinite(V.Z);
	};
	auto IsRotFinite = [](const FRotator& R) -> bool
	{
		return FMath::IsFinite(R.Pitch) && FMath::IsFinite(R.Yaw) && FMath::IsFinite(R.Roll);
	};
	// Sanitize persistent state before interpolation so a prior NaN/Inf can never stick.
	if (!FMath::IsFinite(LeftFootEffectorZ)) { LeftFootEffectorZ = 0.0f; }
	if (!FMath::IsFinite(RightFootEffectorZ)) { RightFootEffectorZ = 0.0f; }
	if (!FMath::IsFinite(PelvisOffsetZ)) { PelvisOffsetZ = 0.0f; }
	if (!IsVecFinite(LeftFootEffectorLoc)) { LeftFootEffectorLoc = FVector::ZeroVector; }
	if (!IsVecFinite(RightFootEffectorLoc)) { RightFootEffectorLoc = FVector::ZeroVector; }
	if (!IsRotFinite(LeftFootRot)) { LeftFootRot = FRotator::ZeroRotator; }
	if (!IsRotFinite(RightFootRot)) { RightFootRot = FRotator::ZeroRotator; }

	if (bEnableFootIK)
	{
		const float TargetPelvis = (bHitL && bHitR) ? FMath::Clamp(FMath::Min(TargetL, TargetR), -12.0f, 6.0f) : 0.0f;
		const float TargetFootZL = bHitL ? FMath::Clamp(TargetL - TargetPelvis, -18.0f, 18.0f) : 0.0f;
		const float TargetFootZR = bHitR ? FMath::Clamp(TargetR - TargetPelvis, -18.0f, 18.0f) : 0.0f;
		LeftFootEffectorZ = FMath::Clamp(FMath::FInterpTo(LeftFootEffectorZ, TargetFootZL, InterpSpd, 14.0f), -18.0f, 18.0f);
		RightFootEffectorZ = FMath::Clamp(FMath::FInterpTo(RightFootEffectorZ, TargetFootZR, InterpSpd, 14.0f), -18.0f, 18.0f);
		if (!FMath::IsFinite(LeftFootEffectorZ)) { LeftFootEffectorZ = 0.0f; }
		if (!FMath::IsFinite(RightFootEffectorZ)) { RightFootEffectorZ = 0.0f; }
		// Convert pure-vertical component-space offset into each foot bone's local space (zero XY snap!)
		const FQuat FootLQuat = SkelMesh->GetSocketTransform(TEXT("foot_l"), RTS_Component).GetRotation();
		const FQuat FootRQuat = SkelMesh->GetSocketTransform(TEXT("foot_r"), RTS_Component).GetRotation();
		LeftFootEffectorLoc = (!FootLQuat.ContainsNaN() && FootLQuat.SizeSquared() > KINDA_SMALL_NUMBER)
			? FootLQuat.GetNormalized().UnrotateVector(FVector(0.0f, 0.0f, LeftFootEffectorZ))
			: FVector::ZeroVector;
		RightFootEffectorLoc = (!FootRQuat.ContainsNaN() && FootRQuat.SizeSquared() > KINDA_SMALL_NUMBER)
			? FootRQuat.GetNormalized().UnrotateVector(FVector(0.0f, 0.0f, RightFootEffectorZ))
			: FVector::ZeroVector;
		if (!IsVecFinite(LeftFootEffectorLoc)) { LeftFootEffectorLoc = FVector::ZeroVector; }
		if (!IsVecFinite(RightFootEffectorLoc)) { RightFootEffectorLoc = FVector::ZeroVector; }
		PelvisOffsetZ = FMath::Clamp(FMath::FInterpTo(PelvisOffsetZ, TargetPelvis, InterpSpd, 12.0f), -12.0f, 6.0f);
		if (!FMath::IsFinite(PelvisOffsetZ)) { PelvisOffsetZ = 0.0f; }
		LeftFootRot = FMath::RInterpTo(LeftFootRot, RotL, InterpSpd, 12.0f);
		RightFootRot = FMath::RInterpTo(RightFootRot, RotR, InterpSpd, 12.0f);
		if (!IsRotFinite(LeftFootRot)) { LeftFootRot = FRotator::ZeroRotator; }
		if (!IsRotFinite(RightFootRot)) { RightFootRot = FRotator::ZeroRotator; }
		if (bCapturedBaseMeshZ && FMath::IsFinite(BaseMeshRelZ))
		{
			FVector Rel = SkelMesh->GetRelativeLocation();
			Rel.Z = BaseMeshRelZ + PelvisOffsetZ;
			if (FMath::IsFinite(Rel.Z))
			{
				SkelMesh->SetRelativeLocation(Rel);
			}
		}
	}
	else
	{
		LeftFootEffectorZ = FMath::FInterpTo(LeftFootEffectorZ, 0.0f, InterpSpd, 10.0f);
		RightFootEffectorZ = FMath::FInterpTo(RightFootEffectorZ, 0.0f, InterpSpd, 10.0f);
		// LeftFootEffectorLoc / RightFootEffectorLoc are consumed in BCS_BoneSpace: blend directly to zero.
		LeftFootEffectorLoc = FMath::VInterpTo(LeftFootEffectorLoc, FVector::ZeroVector, InterpSpd, 14.0f);
		RightFootEffectorLoc = FMath::VInterpTo(RightFootEffectorLoc, FVector::ZeroVector, InterpSpd, 14.0f);
		PelvisOffsetZ = FMath::Clamp(FMath::FInterpTo(PelvisOffsetZ, 0.0f, InterpSpd, 10.0f), -12.0f, 6.0f);
		LeftFootRot = FMath::RInterpTo(LeftFootRot, FRotator::ZeroRotator, InterpSpd, 10.0f);
		RightFootRot = FMath::RInterpTo(RightFootRot, FRotator::ZeroRotator, InterpSpd, 10.0f);
		if (!FMath::IsFinite(LeftFootEffectorZ)) { LeftFootEffectorZ = 0.0f; }
		if (!FMath::IsFinite(RightFootEffectorZ)) { RightFootEffectorZ = 0.0f; }
		if (!FMath::IsFinite(PelvisOffsetZ)) { PelvisOffsetZ = 0.0f; }
		if (!IsVecFinite(LeftFootEffectorLoc)) { LeftFootEffectorLoc = FVector::ZeroVector; }
		if (!IsVecFinite(RightFootEffectorLoc)) { RightFootEffectorLoc = FVector::ZeroVector; }
		if (!IsRotFinite(LeftFootRot)) { LeftFootRot = FRotator::ZeroRotator; }
		if (!IsRotFinite(RightFootRot)) { RightFootRot = FRotator::ZeroRotator; }
		if (bCapturedBaseMeshZ && FMath::IsFinite(BaseMeshRelZ) && !bIsBossOwner && !bDeadNow && SkelMesh)
		{
			FVector Rel = SkelMesh->GetRelativeLocation();
			Rel.Z = BaseMeshRelZ + PelvisOffsetZ;
			if (FMath::IsFinite(Rel.Z))
			{
				SkelMesh->SetRelativeLocation(Rel);
			}
		}
	}
}
