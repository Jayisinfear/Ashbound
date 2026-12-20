#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GameplayTagContainer.h"
#include "AshboundAnimInstance.generated.h"

class UCombatStateComponent;
class UPostureComponent;
class UCharacterMovementComponent;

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

	UFUNCTION(BlueprintCallable, Category = "Animation|Face")
	void StopDialogueLipSync();

	/** Keeps subtle blinking & listening head orientation alive while another character speaks. */
	UFUNCTION(BlueprintCallable, Category = "Animation|Face")
	void SetCutsceneListening(bool bActive, FRotator LookRot = FRotator::ZeroRotator);

	/** Updates live component-space head-bone delta so the speaker looks directly into the camera. */
	UFUNCTION(BlueprintCallable, Category = "Animation|Face")
	void SetCutsceneGazeTarget(bool bActive, FRotator CompSpaceHeadDelta, bool bSnapImmediate = false);

	UFUNCTION(BlueprintPure, Category = "Animation|Face")
	FRotator GetAppliedHeadRot() const { return FaceHeadRot; }

	/** Forces a specific mouth-open/blink alpha for automated close-up visual verification. */
	UFUNCTION(BlueprintCallable, Category = "Animation|Face")
	void SetManualFacePreview(bool bEnable, float OpenAlpha, float WideAlpha, float BlinkAlpha);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation|Face")
	float JawOpenSign = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation|Face")
	float JawMaxAngleDeg = 16.0f;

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
	FVector FaceLipLowerLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceLipCornerLLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FVector FaceLipCornerRLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FRotator FaceBrowLRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FRotator FaceBrowRRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FRotator FaceBlinkRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	FRotator FaceHeadRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Animation|Face")
	float CurrentLipAmp = 0.0f;

private:
	void CacheOwnerReferences();
	void UpdateFacialAnimation(float DeltaSeconds);
	float BreathClock = 0.0f;
	float BaseMeshRelZ = -96.0f;
	bool bCapturedBaseMeshZ = false;
	bool bIsBossOwner = false;

	// Dialogue lip-sync & expressive acting state
	bool bLipSyncActive = false;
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
	FRotator TargetHeadLook = FRotator::ZeroRotator;
	FRotator SavedListeningHeadLook = FRotator::ZeroRotator;
	TArray<float> LipAmpCurve;
	TArray<float> LipBrightCurve;
	UPROPERTY(Transient)
	TObjectPtr<ACharacter> CachedCharacter;

	UPROPERTY(Transient)
	TObjectPtr<UCharacterMovementComponent> CachedMovement;

	UPROPERTY(Transient)
	TObjectPtr<UCombatStateComponent> CachedCombatState;

	UPROPERTY(Transient)
	TObjectPtr<UPostureComponent> CachedPosture;
};
