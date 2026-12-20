// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Combat/AshboundCombatTypes.h"
#include "AshboundPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;
class UAshboundHUDWidget;
class UAshboundInventoryWidget;
class UAshboundMenuWidget;
class ASculptorsIdol;
class UAudioComponent;
class UAshboundSaveGame;
enum class EAshboundCutsceneId : uint8;

UCLASS(abstract)
class AAshboundPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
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

	UFUNCTION(BlueprintCallable, Category = "Cinematic")
	void SetCinematicHUDHidden(bool bHideHUD);

	UFUNCTION(BlueprintCallable, Category = "Cinematic")
	bool TryPlayBossIntroCutscene(AActor* LinkedBoss);

	UFUNCTION(BlueprintCallable, Category = "Cinematic")
	void PlayFloatingVoiceBeat(FName LineId, const FText& SpeakerName, const FText& SubtitleText, bool bIsBossAccent = true);

	UFUNCTION(BlueprintPure, Category = "Cinematic")
	bool IsCutscenePlaying() const;

	UFUNCTION(Exec)
	void PlayCutscene(int32 ActNum);

	UFUNCTION(Exec)
	void FreezeCutsceneShot(int32 ActNum, int32 ShotIdx, float NormT = 0.45f, float JawOpen = -1.0f);

	UFUNCTION(Exec)
	void SkipActiveCutscene();

	UFUNCTION(BlueprintCallable, Category = "Save")
	void SavePlayerProgress();

	UFUNCTION(BlueprintCallable, Category = "Save")
	void MarkBossDefeatedAndSave();

	UFUNCTION(BlueprintPure, Category = "Save")
	bool WasBossDefeated() const { return bBossDefeatedSaved; }

	UFUNCTION(BlueprintCallable, Category = "Save")
	void RematchBoss();

	UFUNCTION(BlueprintCallable, Category = "Save")
	void StartNewGame();

	UFUNCTION(BlueprintCallable, Category = "Settings")
	void ApplyAudioSettings(float InMaster, float InSFX, float InAmb, float InMusic);

	UFUNCTION(BlueprintCallable, Category = "Settings")
	void ApplyGraphicsPreset(int32 PresetIndex);

protected:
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
	bool bSaveLoaded = false;
	bool bSuppressSave = false;
	bool bAct1PendingAfterTitle = true;
	bool bAct2Scheduled = false;
	TWeakObjectPtr<AActor> PendingBossAfterAct3;
	EPlayerWeaponType LoadedWeapon = EPlayerWeaponType::Sword;
	EPlayerArmorType LoadedArmor = EPlayerArmorType::KnightPlate;
	int32 LoadedAshRunes = 0;
	int32 LoadedVigorLevel = 1;
	int32 LoadedEnduranceLevel = 1;
	int32 LoadedStrengthLevel = 1;

	float MasterVolume = 1.0f;
	float SFXVolume = 1.0f;
	float AmbienceVolume = 0.70f;
	float MusicVolume = 0.65f;
	float DialogueDuckScale = 1.0f;
	int32 GraphicsPreset = 1;

	FTimerHandle CrowAmbTimerHandle;
	FTimerHandle Act2RevealTimerHandle;
	FTimerHandle CourtyardWatchTimerHandle;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	bool ShouldUseTouchControls() const;

private:
	void LoadPlayerSave();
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
};
