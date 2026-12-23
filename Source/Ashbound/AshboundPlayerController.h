// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Combat/AshboundCombatTypes.h"
#include "World/AshboundRelicTypes.h"
#include "AshboundPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;
class UAshboundHUDWidget;
class UAshboundInventoryWidget;
class UAshboundMenuWidget;
class ASculptorsIdol;
class AAshboundCharacter;
class UAudioComponent;
class UAshboundSaveGame;
class UAshboundWorldMapWidget;
class AAshboundMapPin;
enum class EAshboundCutsceneId : uint8;

enum class EAshboundJourneyAction : uint8
{
	Move,
	LockOn,
	Attack,
	Dodge,
	Heal,
	PerilousRead,
	Deathblow,
	Grace,
	LevelUp,
	ExplorationReward
};

UCLASS(abstract)
class AAshboundPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="World|Map")
	void ToggleWorldMap();
	void CloseWorldMap();
	void SetWorldMapWaypoint(FVector2D Position, const FText& Name);
	void ClearWorldMapWaypoint();
	UFUNCTION(BlueprintCallable, Category="World|Map")
	bool FastTravelToWorldLocation(FVector2D Position, const FText& DestinationName);
	bool IsWorldMapOpen() const { return bWorldMapVisible; }
	AAshboundMapPin* GetWorldMapPin() const { return WorldMapPin.Get(); }
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	TSubclassOf<UAshboundHUDWidget> HUDWidgetClass;

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void ToggleInventory();

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void CloseInventory();

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool IsInventoryOpen() const { return bInventoryVisible; }

	UFUNCTION(BlueprintCallable, Category = "Menu")
	void OpenGraceMenu(ASculptorsIdol* Idol);

	UFUNCTION(BlueprintCallable, Category = "Menu")
	void OpenPauseMenu();

	UFUNCTION(BlueprintCallable, Category = "Menu")
	void CloseMenu();

	UFUNCTION(BlueprintCallable, Category = "Audio")
	void StartBossMusic();

	UFUNCTION(BlueprintCallable, Category = "Audio")
	void StopBossMusic();

	UFUNCTION(BlueprintCallable, Category = "Audio")
	void SetDialogueAudioDuck(bool bDuck);

	UFUNCTION(BlueprintPure, Category = "Audio")
	float GetDialogueMasterGain() const { return MasterVolume; }

	UFUNCTION(BlueprintPure, Category = "Audio")
	float GetDialogueDuckScale() const { return DialogueDuckScale; }

	UFUNCTION(BlueprintCallable, Category = "Cinematic")
	void SetCinematicHUDHidden(bool bHideHUD);

	UFUNCTION(BlueprintCallable, Category = "Cinematic")
	bool TryPlayBossIntroCutscene(AActor* LinkedBoss);

	UFUNCTION(BlueprintCallable, Category = "Cinematic")
	bool TryPlayGuardianIntroCutscene(AActor* LinkedBoss, FName GuardianId);

	UFUNCTION(BlueprintPure, Category = "Save|Progress")
	bool HasPlayedGuardianIntro(FName GuardianId) const;

	UFUNCTION(BlueprintPure, Category = "Save|World")
	bool HasRungBell(FName BellId) const { return RungBellsSaved.Contains(BellId); }
	void MarkBellRung(FName BellId);

	UFUNCTION(BlueprintPure, Category = "Save|World")
	bool HasLitBrazier(FName BrazierId) const { return LitBraziersSaved.Contains(BrazierId); }
	void MarkBrazierLit(FName BrazierId);

	void HandleToggleMountKey();
	void HandleHorseRearKey();

	UFUNCTION(BlueprintCallable, Category = "Cinematic")
	void PlayFloatingVoiceBeat(FName LineId, const FText& SpeakerName, const FText& SubtitleText, bool bIsBossAccent = true);

	UFUNCTION(BlueprintPure, Category = "Cinematic")
	bool IsCutscenePlaying() const;

	UFUNCTION(Exec)
	void PlayCutscene(int32 ActNum);

	UFUNCTION(Exec)
	void FreezeCutsceneShot(int32 ActNum, int32 ShotIdx, float NormT = 0.45f, float JawOpen = -1.0f);

	UFUNCTION(Exec)
	void FreezePerfShot(int32 ActNum, int32 ShotIdx, float SpeechTimeSec = 0.5f);

	UFUNCTION(Exec)
	void SkipActiveCutscene();

	UFUNCTION(BlueprintCallable, Category = "Save")
	void SavePlayerProgress();

	/** Called when the player rests at an idol; records the safe continuation point. */
	void RegisterRestedCheckpoint(const FTransform& CheckpointTransform);

	UFUNCTION(BlueprintCallable, Category = "Save")
	void MarkBossDefeatedAndSave();

	UFUNCTION(BlueprintPure, Category = "Save")
	bool WasBossDefeated() const { return bBossDefeatedSaved; }

	bool HasDefeatedWorldGuardian(FName Id) const { return DefeatedWorldGuardians.Contains(Id); }
	void MarkWorldGuardianDefeated(FName Id);
	void ShowWorldNotice(const FText& Heading, const FText& Body);
	void UnlockWorldRelic(FName GuardianId);
	bool EquipWorldRelic(EAshboundRelic Relic);
	int32 GetWorldRelicMask() const { return WorldRelicMask; }
	EAshboundRelic GetEquippedWorldRelic() const { return EquippedWorldRelic; }

	UFUNCTION(BlueprintCallable, Category = "Save")
	void RematchBoss();

	UFUNCTION(BlueprintCallable, Category = "Save")
	void StartNewGame();

	UFUNCTION(BlueprintCallable, Category = "World|Travel")
	void OpenPilgrimTrial();

	UFUNCTION(BlueprintCallable, Category = "World|Travel")
	void OpenAshboundArena();

	void NotifyJourneyAction(EAshboundJourneyAction Action);
	bool TryClaimExplorationMemory(class AAshboundCharacter* Player, FName RewardId = TEXT("DefaultEmberMemory"));
	UFUNCTION(BlueprintCallable, Category = "Save|Rewards")
	bool TryClaimLootReward(AAshboundCharacter* PlayerChar, FName RewardId, int32 AshReward, int32 BonusGourds, int32 BonusEmblems, bool bRefillConsumables, const FText& Title, const FText& Body);
	bool HasClaimedExplorationReward(FName RewardId) const;
	bool HasClaimedExplorationMemory() const { return HasClaimedExplorationReward(TEXT("DefaultEmberMemory")); }

	UFUNCTION(BlueprintPure, Category = "Save|Grace")
	bool HasDiscoveredGrace(FName GraceId) const;

	UFUNCTION(BlueprintCallable, Category = "Save|Grace")
	bool DiscoverGrace(FName GraceId, const FText& DisplayName);

	UFUNCTION(BlueprintCallable, Category = "Settings")
	void ApplyAudioSettings(float InMaster, float InSFX, float InAmb, float InMusic);

	UFUNCTION(BlueprintCallable, Category = "Settings")
	void ApplyGraphicsPreset(int32 PresetIndex);

	UFUNCTION(BlueprintCallable, Category = "Settings|Accessibility")
	void ApplySubtitleScale(float InSubtitleScale);

	UFUNCTION(BlueprintCallable, Category = "Settings|Accessibility")
	void ApplyReducedCameraShake(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Settings|Accessibility")
	float GetCameraShakeScale() const { return bReducedCameraShake ? 0.25f : 1.0f; }

protected:
	UPROPERTY(Transient) TObjectPtr<UAshboundWorldMapWidget> ActiveWorldMap;
	UPROPERTY(Transient) TWeakObjectPtr<AAshboundMapPin> WorldMapPin;
	bool bWorldMapVisible = false;
	UPROPERTY(EditAnywhere, Category = "Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	UPROPERTY(EditAnywhere, Category = "Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	UPROPERTY(EditAnywhere, Category = "Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	UPROPERTY(Transient)
	TObjectPtr<UAshboundHUDWidget> ActiveHUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UAshboundInventoryWidget> ActiveInventoryWidget;

	UPROPERTY(Transient)
	TObjectPtr<UAshboundMenuWidget> ActiveMenuWidget;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> AmbWindComp;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BossMusicBaseComp;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BossMusicPercComp;

	UPROPERTY(Transient)
	TWeakObjectPtr<ASculptorsIdol> ActiveGraceIdol;

	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	UPROPERTY(Transient)
	TObjectPtr<class AAshboundCinematicDirector> CinematicDirector;

	bool bInventoryVisible = false;
	bool bMenuVisible = false;
	bool bBossMusicActive = false;
	bool bBossDefeatedSaved = false;
	TArray<FName> DefeatedWorldGuardians;
	int32 WorldRelicMask = 0;
	EAshboundRelic EquippedWorldRelic = EAshboundRelic::None;
	bool bStoryStartedSaved = false;
	bool bSaveLoaded = false;
	bool bSuppressSave = false;
	bool bAct1PendingAfterTitle = true;
	bool bAct2Scheduled = false;
	TWeakObjectPtr<AActor> PendingBossAfterAct3;
	TWeakObjectPtr<AActor> PendingGuardianAfterIntro;
	FName PendingGuardianIntroId;
	EPlayerWeaponType LoadedWeapon = EPlayerWeaponType::Sword;
	EPlayerArmorType LoadedArmor = EPlayerArmorType::KnightPlate;
	int32 LoadedAshRunes = 0;
	int32 LoadedVigorLevel = 1;
	int32 LoadedEnduranceLevel = 1;
	int32 LoadedStrengthLevel = 1;
	bool bHasSavedCheckpoint = false;
	uint8 JourneyGuideStep = 0;
	bool bExplorationMemoryClaimedSaved = false;
	TSet<FName> ClaimedExplorationRewardsSaved;
	TSet<FName> DiscoveredGracesSaved;
	TSet<FName> PlayedGuardianIntrosSaved;
	TSet<FName> RungBellsSaved;
	TSet<FName> LitBraziersSaved;
	int32 BonusMaxGourdsSaved = 0;
	int32 BonusMaxEmblemsSaved = 0;
	bool bFastTravelInProgress = false;
	bool bCheckpointRestorePending = false;
	FTransform LoadedCheckpointTransform = FTransform::Identity;
	FName LoadedCheckpointMapName;

	float MasterVolume = 1.0f;
	float SFXVolume = 1.0f;
	float AmbienceVolume = 0.70f;
	float MusicVolume = 0.65f;
	float DialogueDuckScale = 1.0f;
	int32 GraphicsPreset = 1;
	float SubtitleScale = 1.0f;
	bool bReducedCameraShake = false;

	FTimerHandle CrowAmbTimerHandle;
	FTimerHandle Act2RevealTimerHandle;
	FTimerHandle CourtyardWatchTimerHandle;

	virtual void BeginPlay() override;
#if !UE_BUILD_SHIPPING
	void FocusReviewGuardian(class AAshboundBossCharacter* Guardian);
	TWeakObjectPtr<class ACameraActor> ReviewArtCamera;
	void TickRouteReview(float DeltaSeconds);
	void TickFullAudit(float DeltaSeconds);
	void TickNewFeatureAudit(float DeltaSeconds);
	bool bFullAudit = false;
	bool bNewFeatureAudit = false;
	int32 NewAuditStage = 0;
	int32 NewAuditShotStage = -1;
	int32 NewAuditActionStage = -1;
	double NewAuditStageStart = 0.0;
	int32 FullAuditStage = 0;
	int32 FullAuditShotStage = -1;
	int32 FullAuditActionStage = -1;
	double FullAuditStageStart = 0.0;
	bool bRouteReview = false;
	int32 RouteReviewStage = 0;
	int32 RouteReviewCaptureStage = -1;
	double RouteReviewStageStart = 0.0;
	FVector RouteReviewStartLocation = FVector::ZeroVector;
	bool bRouteReviewPassed = true;
	bool bReviewMapShown = false;
	void TickWildlifeReview(float DeltaSeconds);
	bool bWildlifeReviewCapture = false;
	int32 WildlifeReviewStage = 0;
	int32 WildlifeReviewFrame = 0;
	double WildlifeReviewStageStart = 0.0;
	double WildlifeReviewLastSearchTime = 0.0;
	TWeakObjectPtr<class AAshboundWildlife> WildlifeReviewTarget;
	TWeakObjectPtr<ACameraActor> WildlifeReviewCamera;
#endif
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	bool ShouldUseTouchControls() const;

private:
	void LoadPlayerSave();
	void RestorePendingCheckpoint(AAshboundCharacter* PlayerChar);
	void StartAmbientAudio();
	void PlayRandomCrowCall();
	void EnsureCinematicDirector();
	void CheckCourtyardCleared();
	void TriggerAct2Cutscene();
	void HandleCutsceneFinished(EAshboundCutsceneId FinishedId);
	void PlayUIToggleSound(bool bOpening);
	void HandleEscapePressed();
	void HandleMenuRestAtGrace();
	void HandleMenuOpenInventory();
	void HandleMenuQuit();
	void UpdatePlayerInputBlock();
	void ApplyUIMode(UUserWidget* FocusWidget, bool bShowCursor);
	void StartJourneyGuide();
	void UpdateJourneyGuidePrompt();
	bool IsPilgrimTrialMap() const;
	bool IsOpenWorldMap() const;
	FTimerHandle WorldNoticeTimer;
	FTimerHandle FastTravelDelayTimer;
	FTimerHandle FastTravelFinishTimer;
	void ClearWorldNotice();
	void ApplyBonusConsumableCaps(AAshboundCharacter* PlayerChar, bool bRefill);
	void ExecuteDelayedFastTravel(FVector SafeLocation, FRotator FacingRot, float CapsuleHalfHeight, FText DestinationName);
	void FinishFastTravelTransition(FText DestinationName);
	void CancelPendingFastTravel();
};
