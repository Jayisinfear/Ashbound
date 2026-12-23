#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GameplayTagContainer.h"
#include "AshboundAnimInstance.generated.h"

class UCombatStateComponent;
class UPostureComponent;
class UCharacterMovementComponent;

/**
 * Multi-channel 60 fps phoneme-viseme + upper-face emotion + eye-saccade + head-prosody clip.
 */
USTRUCT(BlueprintType)
struct ASHBOUND_API FFacePerformanceClip
{
	GENERATED_BODY()

	UPROPERTY() float DurationSec = 0.0f;
	UPROPERTY() float SampleFPS = 60.0f;
	UPROPERTY() TArray<float> Jaw;
	UPROPERTY() TArray<float> Pucker;
	UPROPERTY() TArray<float> Wide;
	UPROPERTY() TArray<float> Close;
	UPROPERTY() TArray<float> FV;
	UPROPERTY() TArray<float> Upper;
	UPROPERTY() TArray<float> Tongue;
	UPROPERTY() TArray<float> BrowRaise;
	UPROPERTY() TArray<float> BrowFurrow;
	UPROPERTY() TArray<float> Squint;
	UPROPERTY() TArray<float> EyeYaw;
	UPROPERTY() TArray<float> EyePitch;
	UPROPERTY() TArray<float> Blink;
	UPROPERTY() TArray<float> HeadNod;
	UPROPERTY() TArray<float> HeadTilt;
	UPROPERTY() TArray<float> HeadYaw;

	bool IsValid() const { return DurationSec > 0.0f && SampleFPS > 0.0f && Jaw.Num() > 0; }
};

/**
 * C++ AnimInstance base class so the AnimBP stays minimal graph wiring.
 */
UCLASS()
class ASHBOUND_API UAshboundAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** Runs world FootIK line traces and pelvis grounding strictly on the game thread (thread-safe!). */
	void UpdateFootIKGameThread(float DeltaSeconds);

	/** Starts 60 fps real-audio lip-sync & expressive facial bone playback for a dialogue line. */
	UFUNCTION(BlueprintCallable, Category = "Animation|Face")
	void PlayDialogueLipSync(const TArray<float>& AmpCurve, const TArray<float>& BrightCurve, float SampleFPS, float DurationSec, FRotator BaseHeadLook = FRotator::ZeroRotator);

	/** Starts full 16-channel phoneme-viseme + brow/cheek/eye-saccade/head-prosody performance playback. */
	UFUNCTION(BlueprintCallable, Category = "Animation|Face")
	void PlayDialoguePerformance(const FFacePerformanceClip& Clip);

	/** Freezes performance playback at an exact timestamp (seconds) for deterministic visual verification. */
	UFUNCTION(BlueprintCallable, Category = "Animation|Face")
	void SetDebugPerformanceTime(const FFacePerformanceClip& Clip, float TimeSec);

	UFUNCTION(BlueprintCallable, Category = "Animation|Face")
	void StopDialogueLipSync();

	/** Keeps subtle blinking & listening head orientation alive while another character speaks. */
	UFUNCTION(BlueprintCallable, Category = "Animation|Face")
	void SetCutsceneListening(bool bActive, FRotator LookRot = FRotator::ZeroRotator);

	/** Updates live component-space camera eye-line base pose; organic nods/tilts/saccades layer on top. */
	UFUNCTION(BlueprintCallable, Category = "Animation|Face")
	void SetCutsceneGazeTarget(bool bActive, FRotator CompSpaceHeadBase, bool bSnapImmediate = false);
	void SetCutsceneReactionCue(float StartNorm, float DurationSec, float NodDeg, float TiltDeg, float EyeYawDeg, float HeadYawDeg);

	UFUNCTION(BlueprintPure, Category = "Animation|Face")
	FRotator GetAppliedHeadRot() const { return FaceHeadRot; }

	/** Forces a specific mouth-open/blink alpha for automated close-up visual verification. */
	UFUNCTION(BlueprintCallable, Category = "Animation|Face")
	void SetManualFacePreview(bool bEnable, float OpenAlpha, float WideAlpha, float BlinkAlpha);

	/** Drives Elden Ring Torrent-style saddle seating pose on Greystone bones in Component Space. */
	UFUNCTION(BlueprintCallable, Category = "Animation|Mount")
	void SetMountedPoseState(bool bMounted, float SpeedNorm, float BankRollDeg, float LeanPitchDeg, float BobZ, bool bSuppressRightArm);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation|Face")
	float JawOpenSign = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation|Face")
	float JawMaxAngleDeg = 10.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation|Face")
	float EyeYawSign = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation|Face")
	float EyePitchSign = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation|Face")
	float LowerLidSquintSign = -1.0f;

protected:
	UPROPERTY(BlueprintReadOnly, Category = "Animation|Locomotion")
	float GroundSpeed = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Locomotion")
	float MovementDirection = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Locomotion")
	bool bIsAirborne = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Locomotion")
	bool bShouldMove = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Combat")
	bool bIsLockedOn = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Combat")
	bool bIsGuarding = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Combat")
	bool bIsPostureBroken = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Combat")
	bool bIsHealing = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Combat")
	bool bIsDead = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Combat")
	FGameplayTagContainer ActiveCombatTags;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|FootIK")
	bool bEnableFootIK = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|FootIK")
	float LeftFootEffectorZ = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|FootIK")
	float RightFootEffectorZ = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|FootIK")
	float PelvisOffsetZ = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|FootIK")
	FRotator LeftFootRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|FootIK")
	FRotator RightFootRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|FootIK")
	FVector LeftFootEffectorLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|FootIK")
	FVector RightFootEffectorLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Secondary")
	float UpperBodyBreathPitch = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Secondary")
	FRotator UpperBodyBreathRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Secondary")
	float GuardArmBlend = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	bool bEnableFaceAnim = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FRotator FaceJawRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceLipUpperMidLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceLipUpperOuterLLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceLipUpperOuterRLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceLipLowerLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceLipLowerOuterLLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceLipLowerOuterRLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceLipCornerLLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceLipCornerRLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceTongueLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceBrowCenterLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceBrowLLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceBrowRLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceBrowOuterLLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceBrowOuterRLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceCheekLLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceCheekRLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceNoseBridgeLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FRotator FaceEyeLRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FRotator FaceEyeRRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FRotator FaceBlinkRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FRotator FaceLidLowerRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FRotator FaceHeadRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	float CurrentLipAmp = 0.0f;

	// --- Torrent-style Warhorse Rider Seating Pose (Component Space additive offsets in ABP_Greystone) ---
	UPROPERTY(BlueprintReadOnly, Category = "Animation|Mount")
	bool bIsMounted = false;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Mount")
	FVector RiderPelvisOffset = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Mount")
	FRotator RiderThighLRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Mount")
	FRotator RiderThighRRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Mount")
	FRotator RiderCalfLRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Mount")
	FRotator RiderCalfRRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Mount")
	FRotator RiderFootLRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Mount")
	FRotator RiderFootRRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Mount")
	FRotator RiderSpineRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Mount")
	FRotator RiderUpperArmLRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Mount")
	FRotator RiderLowerArmLRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Mount")
	FRotator RiderUpperArmRRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Mount")
	FRotator RiderLowerArmRRot = FRotator::ZeroRotator;

private:
	void CacheOwnerReferences();
	void UpdateFacialAnimation(float DeltaSeconds);
	void ResetFaceOutputs();
	float BreathClock = 0.0f;
	float BaseMeshRelZ = -96.0f;
	bool bCapturedBaseMeshZ = false;
	bool bIsBossOwner = false;

	// Dialogue lip-sync & expressive acting state
	bool bLipSyncActive = false;
	bool bPerfClipActive = false;
	bool bPerfFrozen = false;
	bool bCutsceneListening = false;
	bool bCutsceneGazeActive = false;
	bool bManualFacePreview = false;
	float ManualOpenAlpha = 0.0f;
	float ManualWideAlpha = 0.0f;
	float ManualBlinkAlpha = 0.0f;
	float LipSyncElapsed = 0.0f;
	float LipSyncDuration = 0.0f;
	float LipSampleFPS = 60.0f;
	float SmoothLipAmp = 0.0f;
	float SmoothLipBright = 0.0f;
	float BlinkCooldown = 2.4f;
	float BlinkTimer = -1.0f;
	float IdleSaccadeCooldown = 0.7f;
	float IdleEyeYaw = 0.0f;
	float IdleEyePitch = 0.0f;
	float CutsceneGlanceCooldown = 0.65f;
	float CutsceneGlanceElapsed = 0.0f;
	float CutsceneGlanceDuration = 0.8f;
	float CutsceneGlanceYaw = 0.0f;
	float CutsceneGlancePitch = 0.0f;
	float CutsceneGlanceNod = 0.0f;
	float CutsceneGlanceTilt = 0.0f;
	bool bCutsceneReactionCueActive = false;
	float CutsceneReactionStartSec = 0.0f;
	float CutsceneReactionDurationSec = 0.62f;
	float CutsceneReactionNodDeg = 0.0f;
	float CutsceneReactionTiltDeg = 0.0f;
	float CutsceneReactionEyeYawDeg = 0.0f;
	float CutsceneReactionHeadYawDeg = 0.0f;
	float CurEyeYaw = 0.0f;
	float CurEyePitch = 0.0f;
	FRotator TargetHeadLook = FRotator::ZeroRotator;
	FRotator SavedListeningHeadLook = FRotator::ZeroRotator;
	TArray<float> LipAmpCurve;
	TArray<float> LipBrightCurve;
	FFacePerformanceClip ActivePerfClip;
	UPROPERTY(Transient)
	TObjectPtr<ACharacter> CachedCharacter;

	UPROPERTY(Transient)
	TObjectPtr<UCharacterMovementComponent> CachedMovement;

	UPROPERTY(Transient)
	TObjectPtr<UCombatStateComponent> CachedCombatState;

	UPROPERTY(Transient)
	TObjectPtr<UPostureComponent> CachedPosture;
};
