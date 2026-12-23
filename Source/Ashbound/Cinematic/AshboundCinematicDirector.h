#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Animation/AshboundAnimInstance.h"
#include "UObject/SoftObjectPath.h"
#include "AshboundCinematicDirector.generated.h"

class ACineCameraActor;
class UPointLightComponent;
class UAudioComponent;
class USoundBase;
class UAshboundCinematicWidget;
class AAshboundCharacter;
class ACharacter;
class AAshboundEnemy;
class AAshboundBossCharacter;
class AAshboundPlayerController;

UENUM(BlueprintType)
enum class EAshboundCutsceneId : uint8
{
	None,
	Act1_CourtyardOath,
	Act2_ToriiThreshold,
	Act3_SanctumConfrontation,
	Guardian_GroveIntro,
	Guardian_FoundryIntro,
	Guardian_CitadelIntro
};

UENUM(BlueprintType)
enum class ECineActorRole : uint8
{
	None,
	Player,
	Warden,
	Boss,
	ToriiCenter
};

struct FLipSyncClipData
{
	FName LineId;
	float DurationSec = 3.0f;
	float SpeechStartSec = 0.0f;
	float SpeechEndSec = 2.5f;
	float SampleFPS = 60.0f;
	TArray<float> Amp;
	TArray<float> Bright;
};

struct FAshboundCineShot
{
	FName LineId;
	/** Optional direct USoundWave/USoundBase asset path (e.g. studio Paragon VO outside /Game/Ashbound/Audio/Dialogue). */
	FSoftObjectPath DirectSoundPath;
	FText SpeakerName;
	FText SubtitleText;
	ECineActorRole SpeakerRole = ECineActorRole::None;
	ECineActorRole FocusRole = ECineActorRole::Player;

	// Camera positions expressed in focus-actor local frame: X=along speaker's facing forward, Y=right, Z=up (cm).
	FVector CamLocalStart = FVector(120.0f, 32.0f, 12.0f);
	FVector CamLocalEnd = FVector(102.0f, 24.0f, 10.0f);
	// Look target offsets relative to head bone (or actor center + height if no head bone).
	FVector LookOffsetStart = FVector(0.0f, 0.0f, 0.0f);
	FVector LookOffsetEnd = FVector(0.0f, 0.0f, 0.0f);
	// Authored speech reaction: a brief eye break leads a restrained head cue.
	float ReactionStartNorm = 0.52f;
	float ReactionDurationSec = 0.62f;
	float ReactionNodDeg = 0.0f;
	float ReactionTiltDeg = 0.0f;
	float ReactionEyeYawDeg = 0.0f;
	float ReactionHeadYawDeg = 0.0f;

	float FocalLengthStart = 65.0f;
	float FocalLengthEnd = 72.0f;
	float Aperture = 2.4f;
	float PreDelaySec = 0.14f;
	float PostHoldSec = 0.30f;
	float MinDurationSec = 2.2f;

	bool bUseBossAccent = false;
	bool bDriveBossArmorMorph = false;
	float BossMorphStart = 0.0f;
	float BossMorphEnd = 0.0f;

	// Sculpting close-up fill/rim light so faces pop cleanly against the night courtyard.
	float FillLightIntensity = 1800.0f;
	FLinearColor FillLightColor = FLinearColor(1.0f, 0.84f, 0.62f);
	FVector FillLocalOffset = FVector(95.0f, -65.0f, 32.0f);
	bool bUseWorldAnchor = false;
	FVector WorldCamStart = FVector::ZeroVector;
	FVector WorldCamEnd = FVector::ZeroVector;
	FVector WorldLookStart = FVector::ZeroVector;
	FVector WorldLookEnd = FVector::ZeroVector;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnAshboundCutsceneFinished, EAshboundCutsceneId);

/**
 * Runtime director orchestrating Ashbound's three-act story cutscenes with real studio-recorded
 * human voice acting, 60 fps facial bone lip-sync, ACineCameraActor lenses/DoF, letterbox UI,
 * audio ducking, AI suspension, and non-blocking in-fight boss voice beats.
 */
UCLASS()
class ASHBOUND_API AAshboundCinematicDirector : public AActor
{
	GENERATED_BODY()

public:
	AAshboundCinematicDirector();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Cinematic")
	bool PlayCutscene(EAshboundCutsceneId CutsceneId, bool bForceReplay = false);

	UFUNCTION(BlueprintCallable, Category = "Cinematic")
	bool PlayCutsceneForBoss(EAshboundCutsceneId CutsceneId, AActor* TargetBoss);

	UFUNCTION(BlueprintCallable, Category = "Cinematic")
	void SkipCutscene();

	/** Plays a non-blocking mid-fight or victory voice line with bottom cinema subtitle (no camera lock). */
	UFUNCTION(BlueprintCallable, Category = "Cinematic")
	void PlayFloatingVoiceBeat(FName LineId, const FText& SpeakerName, const FText& SubtitleText, bool bIsBossAccent = true);
	void SetSubtitleScale(float Scale);
	void SetActiveVoiceVolume(float Gain);

	UFUNCTION(BlueprintPure, Category = "Cinematic")
	bool IsCutscenePlaying() const { return ActiveCutscene != EAshboundCutsceneId::None; }

	UFUNCTION(BlueprintPure, Category = "Cinematic")
	EAshboundCutsceneId GetActiveCutscene() const { return ActiveCutscene; }

	UFUNCTION(BlueprintCallable, Category = "Cinematic")
	void ResetStoryFlags();

	bool HasPlayedCutscene(EAshboundCutsceneId CutsceneId) const;

	/** Jumps directly to a specific shot/time for deterministic visual verification captures. */
	void DebugFreezeShot(EAshboundCutsceneId CutsceneId, int32 ShotIndex, float NormalizedTime, float ForcedJawOpen = -1.0f);

	/** Freezes a real 16-channel performance clip at an exact speech time (seconds) for visual verification. */
	void DebugFreezePerformanceFrame(EAshboundCutsceneId CutsceneId, int32 ShotIndex, float SpeechTimeSec);

	/** Verifies all dialogue WAVs and lip-sync envelopes exist and load cleanly. */
	bool ValidateDialogueAssets(TArray<FString>& OutErrors) const;

	FOnAshboundCutsceneFinished OnCutsceneFinished;

private:
	UPROPERTY(Transient)
	TObjectPtr<ACineCameraActor> CineCamera;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> KeyFillLight;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveVOComp;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> FloatingVOComp;

	TArray<TWeakObjectPtr<UAudioComponent>> FadingVOComps;

	void StopAllTrackedVO(bool bStopFading);

	UPROPERTY(Transient)
	TObjectPtr<UAshboundCinematicWidget> CineWidget;

	TWeakObjectPtr<AAshboundPlayerController> OwningPC;
	TWeakObjectPtr<AAshboundCharacter> PlayerActor;
	TWeakObjectPtr<AAshboundEnemy> LeadWardenActor;
	TWeakObjectPtr<AAshboundBossCharacter> BossActor;
	TWeakObjectPtr<AAshboundBossCharacter> OverrideBossActor;

	TMap<FName, FLipSyncClipData> LipSyncMap;
	TMap<FName, FFacePerformanceClip> PerformanceMap;
	TSet<EAshboundCutsceneId> PlayedCutscenes;

	EAshboundCutsceneId ActiveCutscene = EAshboundCutsceneId::None;
	TArray<FAshboundCineShot> ActiveShots;
	int32 CurrentShotIdx = 0;
	float ShotElapsed = 0.0f;
	float ShotTotalDuration = 3.0f;
	bool bShotVOLaunched = false;
	bool bDebugFrozen = false;
	float FadeInTimer = 0.0f;
	float FloatingSubTimer = 0.0f;
	bool bFloatingSubActive = false;
	bool bPreCutscenePlayerInvBlock = false;
	bool bCachedCameraState = false;
	FRotator SavedPlayerRot = FRotator::ZeroRotator;
	FRotator SavedWardenRot = FRotator::ZeroRotator;
	FRotator SavedBossRot = FRotator::ZeroRotator;
	FVector SavedPlayerLoc = FVector::ZeroVector;
	FVector SavedWardenLoc = FVector::ZeroVector;
	bool bMovedActorsForStaging = false;
	bool bBossRotationSaved = false;
	bool bSkipBindingsInitialized = false;
	TMap<TWeakObjectPtr<ACharacter>, FVector> CachedRestFaceFwdComp;

	void EnsureWidgetsAndCamera();
	void LoadLipSyncDatabase();
	void LoadPerformanceDatabase();
	void ResolveCastActors();
	void BuildShotsForCutscene(EAshboundCutsceneId CutsceneId, TArray<FAshboundCineShot>& OutShots) const;
	void BeginShot(int32 Index);
	void UpdateShotCameraAndLighting(const FAshboundCineShot& Shot, float Alpha);
	void FinishCutscene(bool bWasSkipped);
	void SetAllEnemiesCinematicPaused(bool bPaused);
	void ClearAllFaceStates();
	void TriggerSpeakerLipSync(const FAshboundCineShot& Shot);
	void CaptureRestFaceForward(ACharacter* Char);
	void UpdateSpeakerGazeToCamera(const FAshboundCineShot& Shot, const FVector& CamPos, bool bSnapImmediate);
	void UpdateListenerGaze(const FAshboundCineShot& Shot, bool bSnapImmediate);
	FVector GetActorHeadWorldLocation(AActor* Actor, float FallbackZ = 158.0f) const;
	FVector GetActorBasisForward(ECineActorRole TargetRole) const;
	AActor* GetRoleActor(ECineActorRole TargetRole) const;
	USoundBase* LoadDialogueWave(FName LineId) const;
	USoundBase* LoadShotSound(const FAshboundCineShot& Shot) const;
	float GetVoiceVolume() const;
	void HandleSkipInput();
};
