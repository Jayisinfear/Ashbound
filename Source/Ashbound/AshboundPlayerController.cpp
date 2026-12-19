// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#include "AshboundPlayerController.h"
#include "AshboundCharacter.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "InputCoreTypes.h"
#include "Blueprint/UserWidget.h"
#include "UI/AshboundHUDWidget.h"
#include "UI/AshboundInventoryWidget.h"
#include "Kismet/GameplayStatics.h"
#include "Ashbound.h"
#include "Widgets/Input/SVirtualJoystick.h"

void AAshboundPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalPlayerController())
	{
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);

		if (HUDWidgetClass)
		{
			ActiveHUDWidget = CreateWidget<UAshboundHUDWidget>(this, HUDWidgetClass);
			if (ActiveHUDWidget)
			{
				ActiveHUDWidget->AddToViewport(0);
			}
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

		// Direct key bindings for Inventory so [I] / [Esc] work immediately without altering binary IMC assets.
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

	if (!ActiveInventoryWidget)
	{
		ActiveInventoryWidget = CreateWidget<UAshboundInventoryWidget>(this, UAshboundInventoryWidget::StaticClass());
		if (ActiveInventoryWidget)
		{
			ActiveInventoryWidget->OnCloseRequested.BindUObject(this, &AAshboundPlayerController::CloseInventory);
		}
	}
	if (!ActiveInventoryWidget)
	{
		return;
	}

	AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn());
	ActiveInventoryWidget->RefreshFromCharacter(PlayerChar);
	if (!ActiveInventoryWidget->IsInViewport())
	{
		ActiveInventoryWidget->AddToViewport(20);
	}
	ActiveInventoryWidget->SetVisibility(ESlateVisibility::Visible);
	bInventoryVisible = true;
	if (PlayerChar)
	{
		PlayerChar->SetInventoryOpen(true);
	}

	FInputModeGameAndUI Mode;
	Mode.SetWidgetToFocus(ActiveInventoryWidget->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);
	SetShowMouseCursor(true);
	PlayInventoryToggleSound();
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
	if (AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()))
	{
		PlayerChar->SetInventoryOpen(false);
	}
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
	PlayInventoryToggleSound();
}

void AAshboundPlayerController::OnUnPossess()
{
	CloseInventory();
	Super::OnUnPossess();
}

void AAshboundPlayerController::HandleEscapePressed()
{
	if (bInventoryVisible)
	{
		CloseInventory();
	}
}

void AAshboundPlayerController::PlayInventoryToggleSound()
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
				UGameplayStatics::PlaySound2D(GetWorld(), State->FeedbackData->UIOpenSFX, 0.75f, bInventoryVisible ? 1.0f : 0.90f);
			}
		}
	}
}

bool AAshboundPlayerController::ShouldUseTouchControls() const
{
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}
