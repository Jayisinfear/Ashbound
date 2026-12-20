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
	TObjectPtr<UAudioComponent> AmbFireComp;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BossMusicBaseComp;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BossMusicPercComp;

	UPROPERTY(Transient)
	TWeakObjectPtr<ASculptorsIdol> ActiveGraceIdol;

	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	bool bInventoryVisible = false;
	bool bMenuVisible = false;
	bool bBossMusicActive = false;
	bool bBossDefeatedSaved = false;
	bool bSaveLoaded = false;
	bool bSuppressSave = false;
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
	int32 GraphicsPreset = 1;

	FTimerHandle CrowAmbTimerHandle;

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
	void PlayUIToggleSound(bool bOpening);
	void HandleEscapePressed();
	void HandleMenuRestAtGrace();
	void HandleMenuOpenInventory();
	void HandleMenuQuit();
	void UpdatePlayerInputBlock();
	void ApplyUIMode(UUserWidget* FocusWidget, bool bShowCursor);
};
