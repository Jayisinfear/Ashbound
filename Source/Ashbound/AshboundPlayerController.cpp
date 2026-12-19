// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#include "AshboundPlayerController.h"
#include "AshboundCharacter.h"
#include "AshboundSaveGame.h"
#include "World/SculptorsIdol.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Components/AudioComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "InputMappingContext.h"
#include "InputCoreTypes.h"
#include "Blueprint/UserWidget.h"
#include "UI/AshboundHUDWidget.h"
#include "UI/AshboundInventoryWidget.h"
#include "UI/AshboundMenuWidget.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Ashbound.h"
#include "Widgets/Input/SVirtualJoystick.h"

void AAshboundPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalPlayerController())
	{
		LoadPlayerSave();
		if (HUDWidgetClass)
		{
			ActiveHUDWidget = CreateWidget<UAshboundHUDWidget>(this, HUDWidgetClass);
			if (ActiveHUDWidget)
			{
				ActiveHUDWidget->AddToViewport(0);
			}
		}
		StartAmbientAudio();

		// Show sleek dark-fantasy Title Screen on launch!
		if (!ActiveMenuWidget)
		{
			ActiveMenuWidget = CreateWidget<UAshboundMenuWidget>(this, UAshboundMenuWidget::StaticClass());
			if (ActiveMenuWidget)
			{
				ActiveMenuWidget->OnPlayOrResume.BindUObject(this, &AAshboundPlayerController::CloseMenu);
				ActiveMenuWidget->OnOpenInventory.BindUObject(this, &AAshboundPlayerController::HandleMenuOpenInventory);
				ActiveMenuWidget->OnRestAtGrace.BindUObject(this, &AAshboundPlayerController::HandleMenuRestAtGrace);
				ActiveMenuWidget->OnSaveGame.BindUObject(this, &AAshboundPlayerController::SavePlayerProgress);
				ActiveMenuWidget->OnQuitGame.BindUObject(this, &AAshboundPlayerController::HandleMenuQuit);
				ActiveMenuWidget->OnAudioChanged.BindUObject(this, &AAshboundPlayerController::ApplyAudioSettings);
				ActiveMenuWidget->OnGraphicsPresetChanged.BindUObject(this, &AAshboundPlayerController::ApplyGraphicsPreset);
			}
		}
		if (ActiveMenuWidget)
		{
			ActiveMenuWidget->SyncSettingsValues(MasterVolume, SFXVolume, AmbienceVolume, MusicVolume, GraphicsPreset);
			ActiveMenuWidget->SetMenuMode(EAshboundMenuMode::Title);
			ActiveMenuWidget->AddToViewport(30);
			ActiveMenuWidget->SetVisibility(ESlateVisibility::Visible);
			bMenuVisible = true;
			UpdatePlayerInputBlock();
			ApplyUIMode(ActiveMenuWidget, true);
		}
	}

	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);
		if (MobileControlsWidget)
		{
			MobileControlsWidget->AddToPlayerScreen(0);
		}
		else
		{
			UE_LOG(LogAshbound, Error, TEXT("Could not spawn mobile controls widget."));
		}
	}
}

void AAshboundPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(CrowAmbTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AAshboundPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (IsLocalPlayerController())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}

		if (InputComponent)
		{
			FInputKeyBinding& ToggleBind = InputComponent->BindKey(EKeys::I, IE_Pressed, this, &AAshboundPlayerController::ToggleInventory);
			ToggleBind.bExecuteWhenPaused = true;
			FInputKeyBinding& EscBind = InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AAshboundPlayerController::HandleEscapePressed);
			EscBind.bExecuteWhenPaused = true;
			EscBind.bConsumeInput = false;
		}
	}
}

void AAshboundPlayerController::LoadPlayerSave()
{
	if (!UGameplayStatics::DoesSaveGameExist(UAshboundSaveGame::DefaultSlotName, UAshboundSaveGame::DefaultUserIndex))
	{
		return;
	}
	if (UAshboundSaveGame* Save = Cast<UAshboundSaveGame>(UGameplayStatics::LoadGameFromSlot(UAshboundSaveGame::DefaultSlotName, UAshboundSaveGame::DefaultUserIndex)))
	{
		MasterVolume = FMath::Clamp(Save->MasterVolume, 0.0f, 1.0f);
		SFXVolume = FMath::Clamp(Save->SFXVolume, 0.0f, 1.0f);
		AmbienceVolume = FMath::Clamp(Save->AmbienceVolume, 0.0f, 1.0f);
		MusicVolume = FMath::Clamp(Save->MusicVolume, 0.0f, 1.0f);
		GraphicsPreset = FMath::Clamp(Save->GraphicsPreset, 0, 2);
		bBossDefeatedSaved = Save->bBossDefeated;
		LoadedWeapon = Save->EquippedWeapon;
		LoadedArmor = Save->EquippedArmor;
		LoadedAshRunes = FMath::Max(0, Save->AshRunes);
		LoadedVigorLevel = FMath::Clamp(Save->VigorLevel, 1, 99);
		LoadedEnduranceLevel = FMath::Clamp(Save->EnduranceLevel, 1, 99);
		LoadedStrengthLevel = FMath::Clamp(Save->StrengthLevel, 1, 99);
		bSaveLoaded = true;
		if (AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()))
		{
			PlayerChar->ApplyStatLevels(LoadedVigorLevel, LoadedEnduranceLevel, LoadedStrengthLevel, LoadedAshRunes);
			PlayerChar->EquipArmor(LoadedArmor, /*bPlayAudio=*/false);
			PlayerChar->EquipWeapon(LoadedWeapon, /*bPlayAudio=*/false);
		}
		ApplyAudioSettings(MasterVolume, SFXVolume, AmbienceVolume, MusicVolume);
		ApplyGraphicsPreset(GraphicsPreset);
	}
}

void AAshboundPlayerController::SavePlayerProgress()
{
	UAshboundSaveGame* Save = Cast<UAshboundSaveGame>(UGameplayStatics::CreateSaveGameObject(UAshboundSaveGame::StaticClass()));
	if (!Save)
	{
		return;
	}
	if (const AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()))
	{
		Save->EquippedWeapon = PlayerChar->GetEquippedWeapon();
		Save->EquippedArmor = PlayerChar->GetEquippedArmor();
		Save->AshRunes = PlayerChar->GetAshRunes();
		Save->VigorLevel = PlayerChar->GetVigorLevel();
		Save->EnduranceLevel = PlayerChar->GetEnduranceLevel();
		Save->StrengthLevel = PlayerChar->GetStrengthLevel();
		LoadedWeapon = Save->EquippedWeapon;
		LoadedArmor = Save->EquippedArmor;
		LoadedAshRunes = Save->AshRunes;
		LoadedVigorLevel = Save->VigorLevel;
		LoadedEnduranceLevel = Save->EnduranceLevel;
		LoadedStrengthLevel = Save->StrengthLevel;
		bSaveLoaded = true;
	}
	else if (bSaveLoaded)
	{
		Save->EquippedWeapon = LoadedWeapon;
		Save->EquippedArmor = LoadedArmor;
		Save->AshRunes = LoadedAshRunes;
		Save->VigorLevel = LoadedVigorLevel;
		Save->EnduranceLevel = LoadedEnduranceLevel;
		Save->StrengthLevel = LoadedStrengthLevel;
	}
	Save->bBossDefeated = bBossDefeatedSaved;
	Save->MasterVolume = MasterVolume;
	Save->SFXVolume = SFXVolume;
	Save->AmbienceVolume = AmbienceVolume;
	Save->MusicVolume = MusicVolume;
	Save->GraphicsPreset = GraphicsPreset;
	UGameplayStatics::SaveGameToSlot(Save, UAshboundSaveGame::DefaultSlotName, UAshboundSaveGame::DefaultUserIndex);
}

void AAshboundPlayerController::MarkBossDefeatedAndSave()
{
	bBossDefeatedSaved = true;
	SavePlayerProgress();
}

void AAshboundPlayerController::ApplyAudioSettings(float InMaster, float InSFX, float InAmb, float InMusic)
{
	MasterVolume = FMath::Clamp(InMaster, 0.0f, 1.0f);
	SFXVolume = FMath::Clamp(InSFX, 0.0f, 1.0f);
	AmbienceVolume = FMath::Clamp(InAmb, 0.0f, 1.0f);
	MusicVolume = FMath::Clamp(InMusic, 0.0f, 1.0f);

	if (AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()))
	{
		if (UCombatStateComponent* State = PlayerChar->GetCombatStateComponent())
		{
			State->SFXVolumeScale = MasterVolume * SFXVolume;
		}
	}
	if (AmbWindComp)
	{
		AmbWindComp->SetVolumeMultiplier(0.32f * MasterVolume * AmbienceVolume);
	}
	if (AmbFireComp)
	{
		AmbFireComp->SetVolumeMultiplier(0.24f * MasterVolume * AmbienceVolume);
	}
	if (BossMusicBaseComp)
	{
		BossMusicBaseComp->SetVolumeMultiplier(0.42f * MasterVolume * MusicVolume);
	}
	if (BossMusicPercComp)
	{
		BossMusicPercComp->SetVolumeMultiplier(0.38f * MasterVolume * MusicVolume);
	}
	SavePlayerProgress();
}

void AAshboundPlayerController::ApplyGraphicsPreset(int32 PresetIndex)
{
	GraphicsPreset = FMath::Clamp(PresetIndex, 0, 2);
	const int32 Q = GraphicsPreset; // 0=Low, 1=Medium, 2=High (capped safely for 6 GB VRAM)
	if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		Settings->SetShadowQuality(Q);
		Settings->SetGlobalIlluminationQuality(FMath::Min(Q + 1, 2));
		Settings->SetReflectionQuality(FMath::Min(Q + 1, 2));
		Settings->SetVisualEffectQuality(Q);
		Settings->SetPostProcessingQuality(FMath::Min(Q + 1, 2));
		Settings->ApplyNonResolutionSettings();
		Settings->SaveSettings();
	}
	SavePlayerProgress();
}

void AAshboundPlayerController::StartAmbientAudio()
{
	if (!GetWorld())
	{
		return;
	}
	const AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn());
	const UCombatFeedbackDataAsset* FB = (PlayerChar && PlayerChar->GetCombatStateComponent())
		? PlayerChar->GetCombatStateComponent()->FeedbackData.Get()
		: nullptr;
	if (!FB)
	{
		return;
	}
	if (FB->AmbWindLoopSFX && !AmbWindComp)
	{
		AmbWindComp = UGameplayStatics::SpawnSound2D(GetWorld(), FB->AmbWindLoopSFX, 0.32f * MasterVolume * AmbienceVolume, 1.0f, 0.0f, nullptr, true, false);
		if (AmbWindComp) { AmbWindComp->bIsUISound = true; AmbWindComp->FadeIn(1.5f, 0.32f * MasterVolume * AmbienceVolume); }
	}
	if (FB->AmbFireLoopSFX && !AmbFireComp)
	{
		AmbFireComp = UGameplayStatics::SpawnSound2D(GetWorld(), FB->AmbFireLoopSFX, 0.24f * MasterVolume * AmbienceVolume, 1.0f, 0.0f, nullptr, true, false);
		if (AmbFireComp) { AmbFireComp->bIsUISound = true; AmbFireComp->FadeIn(1.5f, 0.24f * MasterVolume * AmbienceVolume); }
	}
	if (FB->AmbCrowsSFX)
	{
		GetWorld()->GetTimerManager().SetTimer(CrowAmbTimerHandle, this, &AAshboundPlayerController::PlayRandomCrowCall, 18.0f, true, 9.0f);
	}
}

void AAshboundPlayerController::PlayRandomCrowCall()
{
	if (!GetWorld() || bBossMusicActive)
	{
		return;
	}
	if (const AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()))
	{
		if (const UCombatStateComponent* State = PlayerChar->GetCombatStateComponent(); State && State->FeedbackData && State->FeedbackData->AmbCrowsSFX)
		{
			UGameplayStatics::PlaySound2D(GetWorld(), State->FeedbackData->AmbCrowsSFX, 0.22f * MasterVolume * AmbienceVolume, FMath::FRandRange(0.90f, 1.06f));
		}
	}
}

void AAshboundPlayerController::StartBossMusic()
{
	if (bBossMusicActive || !GetWorld())
	{
		return;
	}
	const AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn());
	const UCombatFeedbackDataAsset* FB = (PlayerChar && PlayerChar->GetCombatStateComponent())
		? PlayerChar->GetCombatStateComponent()->FeedbackData.Get()
		: nullptr;
	if (!FB)
	{
		return;
	}
	bBossMusicActive = true;
	if (FB->BossGateStingerSFX)
	{
		UGameplayStatics::PlaySound2D(GetWorld(), FB->BossGateStingerSFX, 0.72f * MasterVolume * MusicVolume, 1.0f);
	}
	if (FB->BossMusicLoopSFX)
	{
		BossMusicBaseComp = UGameplayStatics::SpawnSound2D(GetWorld(), FB->BossMusicLoopSFX, 0.42f * MasterVolume * MusicVolume, 1.0f, 0.0f, nullptr, true, false);
		if (BossMusicBaseComp) { BossMusicBaseComp->bIsUISound = true; BossMusicBaseComp->FadeIn(1.2f, 0.42f * MasterVolume * MusicVolume); }
	}
	if (FB->BossMusicPercSFX)
	{
		BossMusicPercComp = UGameplayStatics::SpawnSound2D(GetWorld(), FB->BossMusicPercSFX, 0.38f * MasterVolume * MusicVolume, 1.0f, 0.0f, nullptr, true, false);
		if (BossMusicPercComp) { BossMusicPercComp->bIsUISound = true; BossMusicPercComp->FadeIn(1.8f, 0.38f * MasterVolume * MusicVolume); }
	}
}

void AAshboundPlayerController::StopBossMusic()
{
	bBossMusicActive = false;
	if (BossMusicBaseComp)
	{
		BossMusicBaseComp->FadeOut(2.2f, 0.0f);
		BossMusicBaseComp = nullptr;
	}
	if (BossMusicPercComp)
	{
		BossMusicPercComp->FadeOut(1.8f, 0.0f);
		BossMusicPercComp = nullptr;
	}
}

void AAshboundPlayerController::UpdatePlayerInputBlock()
{
	if (AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()))
	{
		PlayerChar->SetInventoryOpen(bInventoryVisible || bMenuVisible);
	}
}

void AAshboundPlayerController::ApplyUIMode(UUserWidget* FocusWidget, bool bShowCursor)
{
	if (bShowCursor && FocusWidget)
	{
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(FocusWidget->TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
		SetShowMouseCursor(true);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
	}
}

void AAshboundPlayerController::ToggleInventory()
{
	if (!IsLocalPlayerController())
	{
		return;
	}
	if (bInventoryVisible)
	{
		CloseInventory();
		return;
	}
	if (bMenuVisible)
	{
		CloseMenu();
	}
	if (!ActiveInventoryWidget)
	{
		ActiveInventoryWidget = CreateWidget<UAshboundInventoryWidget>(this, UAshboundInventoryWidget::StaticClass());
		if (ActiveInventoryWidget)
		{
			ActiveInventoryWidget->OnCloseRequested.BindUObject(this, &AAshboundPlayerController::CloseInventory);
			ActiveInventoryWidget->OnEquipmentChanged.BindUObject(this, &AAshboundPlayerController::SavePlayerProgress);
		}
	}
	if (!ActiveInventoryWidget)
	{
		return;
	}
	ActiveInventoryWidget->RefreshFromCharacter(Cast<AAshboundCharacter>(GetPawn()));
	if (!ActiveInventoryWidget->IsInViewport())
	{
		ActiveInventoryWidget->AddToViewport(20);
	}
	ActiveInventoryWidget->SetVisibility(ESlateVisibility::Visible);
	bInventoryVisible = true;
	UpdatePlayerInputBlock();
	ApplyUIMode(ActiveInventoryWidget, true);
	PlayUIToggleSound(true);
}

void AAshboundPlayerController::CloseInventory()
{
	if (!bInventoryVisible)
	{
		return;
	}
	bInventoryVisible = false;
	if (ActiveInventoryWidget)
	{
		ActiveInventoryWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	UpdatePlayerInputBlock();
	if (!bMenuVisible)
	{
		ApplyUIMode(nullptr, false);
	}
	PlayUIToggleSound(false);
}

void AAshboundPlayerController::OpenGraceMenu(ASculptorsIdol* Idol)
{
	ActiveGraceIdol = Idol;
	if (bInventoryVisible)
	{
		CloseInventory();
	}
	if (!ActiveMenuWidget)
	{
		if (Idol)
		{
			if (AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()))
			{
				Idol->RestAtIdol(PlayerChar);
			}
		}
		return;
	}
	ActiveMenuWidget->SyncSettingsValues(MasterVolume, SFXVolume, AmbienceVolume, MusicVolume, GraphicsPreset);
	if (AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()))
	{
		ActiveMenuWidget->BindPlayerForGrace(PlayerChar);
	}
	ActiveMenuWidget->SetMenuMode(EAshboundMenuMode::Grace);
	if (!ActiveMenuWidget->IsInViewport())
	{
		ActiveMenuWidget->AddToViewport(30);
	}
	ActiveMenuWidget->SetVisibility(ESlateVisibility::Visible);
	bMenuVisible = true;
	UpdatePlayerInputBlock();
	ApplyUIMode(ActiveMenuWidget, true);
	PlayUIToggleSound(true);
}

void AAshboundPlayerController::OpenPauseMenu()
{
	if (bInventoryVisible)
	{
		CloseInventory();
	}
	if (!ActiveMenuWidget)
	{
		return;
	}
	ActiveMenuWidget->SyncSettingsValues(MasterVolume, SFXVolume, AmbienceVolume, MusicVolume, GraphicsPreset);
	ActiveMenuWidget->SetMenuMode(EAshboundMenuMode::Pause);
	if (!ActiveMenuWidget->IsInViewport())
	{
		ActiveMenuWidget->AddToViewport(30);
	}
	ActiveMenuWidget->SetVisibility(ESlateVisibility::Visible);
	bMenuVisible = true;
	UpdatePlayerInputBlock();
	ApplyUIMode(ActiveMenuWidget, true);
	PlayUIToggleSound(true);
}

void AAshboundPlayerController::CloseMenu()
{
	if (!bMenuVisible)
	{
		return;
	}
	bMenuVisible = false;
	if (ActiveMenuWidget)
	{
		ActiveMenuWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	UpdatePlayerInputBlock();
	if (!bInventoryVisible)
	{
		ApplyUIMode(nullptr, false);
	}
	PlayUIToggleSound(false);
}

void AAshboundPlayerController::HandleMenuRestAtGrace()
{
	ASculptorsIdol* Idol = ActiveGraceIdol.Get();
	AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn());
	if (!IsValid(Idol) || !IsValid(PlayerChar))
	{
		return;
	}
	Idol->RestAtIdol(PlayerChar);
	StopBossMusic();
	SavePlayerProgress();
	CloseMenu();
}

void AAshboundPlayerController::HandleMenuOpenInventory()
{
	CloseMenu();
	ToggleInventory();
}

void AAshboundPlayerController::HandleMenuQuit()
{
	SavePlayerProgress();
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

void AAshboundPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (bSaveLoaded)
	{
		if (AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(InPawn))
		{
			PlayerChar->ApplyStatLevels(LoadedVigorLevel, LoadedEnduranceLevel, LoadedStrengthLevel, LoadedAshRunes);
			PlayerChar->EquipArmor(LoadedArmor, /*bPlayAudio=*/false);
			PlayerChar->EquipWeapon(LoadedWeapon, /*bPlayAudio=*/false);
		}
	}
}

void AAshboundPlayerController::OnUnPossess()
{
	CloseInventory();
	CloseMenu();
	Super::OnUnPossess();
}

void AAshboundPlayerController::HandleEscapePressed()
{
	if (bInventoryVisible)
	{
		CloseInventory();
	}
	else if (bMenuVisible)
	{
		CloseMenu();
	}
	else
	{
		OpenPauseMenu();
	}
}

void AAshboundPlayerController::PlayUIToggleSound(bool bOpening)
{
	if (!GetWorld())
	{
		return;
	}
	if (const AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()))
	{
		if (const UCombatStateComponent* State = PlayerChar->GetCombatStateComponent())
		{
			if (State->FeedbackData && State->FeedbackData->UIOpenSFX)
			{
				UGameplayStatics::PlaySound2D(GetWorld(), State->FeedbackData->UIOpenSFX, 0.72f * MasterVolume * SFXVolume, bOpening ? 1.0f : 0.90f);
			}
		}
	}
}

bool AAshboundPlayerController::ShouldUseTouchControls() const
{
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}
