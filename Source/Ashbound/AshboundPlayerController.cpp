// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#include "AshboundPlayerController.h"
#include "UI/AshboundWorldMapWidget.h"
#include "World/AshboundExploration.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "AshboundCharacter.h"
#include "AshboundSaveGame.h"
#include "World/SculptorsIdol.h"
#include "World/BossArenaGate.h"
#include "World/AshboundWorldSubsystem.h"
#include "World/AshboundExplorationReward.h"
#include "AI/AshboundBossCharacter.h"
#include "AI/AshboundCreatureBoss.h"
#include "Mount/AshboundHorseMount.h"
#include "World/AshboundInteractables.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Components/AudioComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "Components/BrushComponent.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/GameUserSettings.h"
#include "InputMappingContext.h"
#include "InputCoreTypes.h"
#include "Blueprint/UserWidget.h"
#include "UI/AshboundHUDWidget.h"
#include "UI/AshboundInventoryWidget.h"
#include "UI/AshboundMenuWidget.h"
#include "Cinematic/AshboundCinematicDirector.h"
#include "AI/AshboundEnemy.h"
#include "AI/CombatAIComponent.h"
#include "Combat/PostureComponent.h"
#include "Components/ProstheticComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Ashbound.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformMisc.h"
#include "Containers/Ticker.h"
#include "EngineUtils.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "World/AshboundFloorSupport.h"
#include "World/AshboundWorldEncounter.h"
#include "World/AshboundGuardianVisual.h"
#include "GameFramework/DamageType.h"
#include "UnrealClient.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"

void AAshboundPlayerController::BeginPlay()
{
	Super::BeginPlay();

#if !UE_BUILD_SHIPPING
	// Optional, read-only presentation capture. Runs in a separate game process.
	if (IsLocalPlayerController() && FParse::Param(FCommandLine::Get(), TEXT("AshboundPresentationCapture")))
	{
		bSuppressSave = true;
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
			[this, Stage = -1, StageStart = FPlatformTime::Seconds(), Camera = TWeakObjectPtr<ACameraActor>(), bCaptured = false](float) mutable
		{
			if (!GetWorld()) { return false; }
			const double Elapsed = FPlatformTime::Seconds() - StageStart;
			if (Stage < 0 && Elapsed < 3.0) { return true; }
			if (Stage < 0 || (bCaptured && Elapsed > 4.0))
			{
				++Stage;
				if (Stage >= 6) { FPlatformMisc::RequestExit(false); return false; }
				if (Stage == 5)
				{
					ToggleWorldMap();
					UE_LOG(LogAshbound, Display, TEXT("[PresentationCapture] World map visible: %s"), bWorldMapVisible ? TEXT("yes") : TEXT("no"));
					StageStart = FPlatformTime::Seconds();
					bCaptured = false;
					return true;
				}
				if (Stage == 0)
				{
					CloseMenu();
					if (ActiveHUDWidget) { ActiveHUDWidget->SetVisibility(ESlateVisibility::Collapsed); }
					Camera = GetWorld()->SpawnActor<ACameraActor>();
				}
				// Four route-side vignettes and one settlement view. Keep these on
				// the playable network so the render review checks placed dressing,
				// not a nearby named site from an arbitrary angle.
				const FVector2D Sites[] = { FVector2D(-58750,-53750), FVector2D(-40000,36250),
					FVector2D(23490,-15350), FVector2D(49750,-41000), FVector2D(-14500,-13000) };
				const FVector2D Offsets[] = { FVector2D(-3500,3500), FVector2D(3500,4000),
					FVector2D(8500,6500), FVector2D(3500,4500), FVector2D(10000,8000) };
				if (!Camera.IsValid()) { FPlatformMisc::RequestExit(false); return false; }
				Camera->GetCameraComponent()->SetFieldOfView(72.f);
				FHitResult Ground;
				FCollisionQueryParams Query(SCENE_QUERY_STAT(PresentationCapture), false, GetPawn());
				const FVector2D Site = Sites[Stage];
				const FVector2D Offset = Offsets[Stage];
				const FVector2D ViewXY = Site + Offset;
				bool bGround = false;
				for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
				{
					FVector Origin, Extent;
					It->GetActorBounds(false, Origin, Extent);
					if (Extent.X < 100000 || Extent.Y < 100000) { continue; }
					if (UStaticMeshComponent* Mesh = It->GetStaticMeshComponent())
					{
						bGround = Mesh->LineTraceComponent(Ground, FVector(ViewXY.X,ViewXY.Y,50000), FVector(ViewXY.X,ViewXY.Y,-50000), Query);
						if (bGround) { break; }
					}
				}
				const FVector Eye(ViewXY.X, ViewXY.Y, (bGround ? Ground.ImpactPoint.Z : 0) + 260);
				const FVector Target = Eye + FVector(-Offset.X,-Offset.Y,Stage == 4 ? 700 : 180);
				Camera->SetActorLocationAndRotation(Eye, (Target - Eye).Rotation());
				SetViewTarget(Camera.Get());
				StageStart = FPlatformTime::Seconds();
				bCaptured = false;
			}
			else if (!bCaptured && Elapsed > 2.0)
			{
				const FString Directory = FPaths::ProjectSavedDir() / TEXT("PresentationReview/Final");
				IFileManager::Get().MakeDirectory(*Directory, true);
				FScreenshotRequest::RequestScreenshot(Directory / FString::Printf(TEXT("Site%d.png"), Stage), Stage == 5, false);
				bCaptured = true;
			}
			return true;
		}));
	}
	bRouteReview = IsLocalPlayerController() && FParse::Param(FCommandLine::Get(), TEXT("AshboundRouteReview"));
	if (bRouteReview)
	{
		bSuppressSave = true;
		if (FParse::Param(FCommandLine::Get(), TEXT("AshboundReviewOriginalFloor")))
		{
			for (TActorIterator<AAshboundFloorSupport> It(GetWorld()); It; ++It) { It->SetActorEnableCollision(false); }
		}
		RouteReviewStageStart = FPlatformTime::Seconds();
		UE_LOG(LogAshbound, Display, TEXT("[RouteReview] Started for %s"), *GetWorld()->GetMapName());
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaSeconds)
		{
			TickRouteReview(DeltaSeconds);
			return bRouteReview;
		}));
	}
	bFullAudit = IsLocalPlayerController() && FParse::Param(FCommandLine::Get(), TEXT("AshboundFullAudit"));
	if (bFullAudit)
	{
		bSuppressSave = true;
		FullAuditStage = 0;
		FullAuditShotStage = -1;
		FullAuditActionStage = -1;
		FullAuditStageStart = FPlatformTime::Seconds();
		UE_LOG(LogAshbound, Display, TEXT("[FullAudit] Started in %s"), *GetWorld()->GetMapName());
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaSeconds)
		{
			TickFullAudit(DeltaSeconds);
			return bFullAudit;
		}));
	}
	bNewFeatureAudit = IsLocalPlayerController() && FParse::Param(FCommandLine::Get(), TEXT("AshboundNewAudit"));
	if (bNewFeatureAudit)
	{
		bSuppressSave = true;
		NewAuditStage = 0;
		NewAuditShotStage = -1;
		NewAuditActionStage = -1;
		NewAuditStageStart = FPlatformTime::Seconds();
		UE_LOG(LogAshbound, Display, TEXT("[NewAudit] Started in %s"), *GetWorld()->GetMapName());
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaSeconds)
		{
			TickNewFeatureAudit(DeltaSeconds);
			return bNewFeatureAudit;
		}));
	}
	bWildlifeReviewCapture = IsLocalPlayerController() && FParse::Param(FCommandLine::Get(), TEXT("AshboundWildlifeReview"));
	if (bWildlifeReviewCapture)
	{
		bSuppressSave = true;
		WildlifeReviewStageStart = FPlatformTime::Seconds();
		UE_LOG(LogAshbound, Display, TEXT("[WildlifeReview] Started in %s"), *GetWorld()->GetMapName());
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaSeconds)
		{
			TickWildlifeReview(DeltaSeconds);
			return bWildlifeReviewCapture;
		}));
	}
#endif

	if (IsLocalPlayerController())
	{
		if (!bSuppressSave) { LoadPlayerSave(); }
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
				ActiveMenuWidget->OnRematchBoss.BindUObject(this, &AAshboundPlayerController::RematchBoss);
				ActiveMenuWidget->OnNewGame.BindUObject(this, &AAshboundPlayerController::StartNewGame);
				ActiveMenuWidget->OnOpenPilgrimTrial.BindUObject(this, &AAshboundPlayerController::OpenPilgrimTrial);
				ActiveMenuWidget->OnOpenAshboundArena.BindUObject(this, &AAshboundPlayerController::OpenAshboundArena);
				ActiveMenuWidget->OnSaveGame.BindUObject(this, &AAshboundPlayerController::SavePlayerProgress);
				ActiveMenuWidget->OnQuitGame.BindUObject(this, &AAshboundPlayerController::HandleMenuQuit);
				ActiveMenuWidget->OnAudioChanged.BindUObject(this, &AAshboundPlayerController::ApplyAudioSettings);
				ActiveMenuWidget->OnGraphicsPresetChanged.BindUObject(this, &AAshboundPlayerController::ApplyGraphicsPreset);
				ActiveMenuWidget->OnSubtitleScaleChanged.BindUObject(this, &AAshboundPlayerController::ApplySubtitleScale);
				ActiveMenuWidget->OnReducedCameraShakeChanged.BindUObject(this, &AAshboundPlayerController::ApplyReducedCameraShake);
			}
		}
		if (ActiveMenuWidget)
		{
			ActiveMenuWidget->SyncSettingsValues(MasterVolume, SFXVolume, AmbienceVolume, MusicVolume, GraphicsPreset, SubtitleScale, bReducedCameraShake);
			ActiveMenuWidget->SetBossDefeatedFlag(bBossDefeatedSaved);
			ActiveMenuWidget->SetMenuMode(EAshboundMenuMode::Title);
			ActiveMenuWidget->AddToViewport(30);
			ActiveMenuWidget->SetVisibility(ESlateVisibility::Visible);
			bMenuVisible = true;
			SetPause(true);
			bAct1PendingAfterTitle = !bStoryStartedSaved && !IsPilgrimTrialMap() && !IsOpenWorldMap();
#if !UE_BUILD_SHIPPING
			if (bRouteReview) { bAct1PendingAfterTitle = false; }
#endif
			UpdatePlayerInputBlock();
			ApplyUIMode(ActiveMenuWidget, true);
		}
		EnsureCinematicDirector();
		const FString RouteMapName = GetWorld() ? UWorld::RemovePIEPrefix(GetWorld()->GetMapName()) : FString();
		if (!HasClaimedExplorationReward(TEXT("DefaultEmberMemory")) && RouteMapName.Contains(TEXT("L_AshboundArena")) && GetWorld())
		{
			FActorSpawnParameters RewardSpawn;
			RewardSpawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			GetWorld()->SpawnActor<AAshboundExplorationReward>(FVector(-420.0f, 1700.0f, 72.0f), FRotator::ZeroRotator, RewardSpawn);
		}
		if (GetWorld())
		{
			GetWorld()->GetTimerManager().SetTimer(CourtyardWatchTimerHandle, this, &AAshboundPlayerController::CheckCourtyardCleared, 0.65f, true, 1.5f);
		}
		if (JourneyGuideStep < 10 && !bAct1PendingAfterTitle && !IsCutscenePlaying())
		{
			StartJourneyGuide();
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

#if !UE_BUILD_SHIPPING
void AAshboundPlayerController::TickWildlifeReview(float DeltaSeconds)
{
	if (!bWildlifeReviewCapture || !GetWorld()) { return; }
	const double Now = FPlatformTime::Seconds();
	const double Elapsed = Now - WildlifeReviewStageStart;
	if (WildlifeReviewStage == 0)
	{
		if (Elapsed < 1.0) { return; }
		// This review runs in a disposable game process. Resume the map directly
		// so closing the title widget cannot trigger story cutscenes or saves.
		bAct1PendingAfterTitle = false;
		bMenuVisible = false;
		SetPause(false);
		if (ActiveMenuWidget) { ActiveMenuWidget->SetVisibility(ESlateVisibility::Collapsed); }
		if (ActiveHUDWidget) { ActiveHUDWidget->SetVisibility(ESlateVisibility::Collapsed); }
		UpdatePlayerInputBlock();
		ApplyUIMode(nullptr, false);
		SetIgnoreMoveInput(true);
		SetIgnoreLookInput(true);
		WildlifeReviewStage = 1;
		WildlifeReviewStageStart = Now;
		WildlifeReviewLastSearchTime = 0.0;
		UE_LOG(LogAshbound, Display, TEXT("[WildlifeReview] Title hidden; world running with player input locked"));
		return;
	}
	if (WildlifeReviewStage == 1)
	{
		if (Elapsed < 10.0 && Now - WildlifeReviewLastSearchTime < 0.25) { return; }
		WildlifeReviewLastSearchTime = Now;
		// Prefer an animal already in its walk cycle so the timed images show
		// actual leg motion rather than only a feeding or idle pose. Reject
		// candidates with set dressing blocking the feet or torso in either view.
		AAshboundWildlife* WalkingCandidate = nullptr;
		AAshboundWildlife* AnyCandidate = nullptr;
		float BestScore = -FLT_MAX;
		const FVector PlayerLocation = GetPawn() ? GetPawn()->GetActorLocation() : FVector::ZeroVector;
		auto IsClearView = [this](AAshboundWildlife* Animal, const FVector& Eye, const FVector& TargetPoint)
		{
			FHitResult Hit;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(WildlifeReviewSightline), false, Animal);
			if (GetPawn()) { Query.AddIgnoredActor(GetPawn()); }
			return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, TargetPoint, ECC_Visibility, Query);
		};
		for (TActorIterator<AAshboundWildlife> It(GetWorld()); It; ++It)
		{
			AAshboundWildlife* Animal = *It;
			if (!Animal || Animal->bMoth || Animal->RoamRadius < 100.f) { continue; }
			if (!AnyCandidate) { AnyCandidate = Animal; }
			const UStaticMeshComponent* MeshComponent = Animal->FindComponentByClass<UStaticMeshComponent>();
			const UStaticMesh* Mesh = MeshComponent ? MeshComponent->GetStaticMesh() : nullptr;
			const FString MeshName = Mesh ? Mesh->GetName() : FString();
			if (!MeshName.StartsWith(TEXT("SM_Exp_GrazerWalk_"))) { continue; }
			const FVector Location = Animal->GetActorLocation();
			const FVector Forward = Animal->GetActorForwardVector();
			const FVector Right = Animal->GetActorRightVector();
			const FVector SideEye = Location - Right * 360.f + FVector(0,0,60.f);
			const FVector FrontEye = Location + Forward * 410.f + FVector(0,0,60.f);
			const bool bSideClear = IsClearView(Animal, SideEye, Location + FVector(0,0,12.f)) &&
				IsClearView(Animal, SideEye, Location + FVector(0,0,95.f));
			const bool bFrontClear = IsClearView(Animal, FrontEye, Location + FVector(0,0,12.f)) &&
				IsClearView(Animal, FrontEye, Location + FVector(0,0,95.f));
			const float Score = (bSideClear ? 10000.f : 0.f) + (bFrontClear ? 10000.f : 0.f) +
				Animal->RoamRadius - FVector::Dist2D(PlayerLocation, Location) * 0.001f;
			if (Score > BestScore) { BestScore = Score; WalkingCandidate = Animal; }
		}
		if (WalkingCandidate)
		{
			WildlifeReviewTarget = WalkingCandidate;
			WildlifeReviewCamera = GetWorld()->SpawnActor<ACameraActor>();
			if (!WildlifeReviewCamera.IsValid())
			{
				UE_LOG(LogAshbound, Error, TEXT("[WildlifeReview] Could not spawn review camera"));
				bWildlifeReviewCapture = false;
				FPlatformMisc::RequestExit(false);
				return;
			}
			WildlifeReviewCamera->GetCameraComponent()->SetFieldOfView(55.f);
			SetViewTarget(WildlifeReviewCamera.Get());
			WildlifeReviewStage = 2;
			WildlifeReviewFrame = 0;
			WildlifeReviewStageStart = Now;
			UE_LOG(LogAshbound, Display, TEXT("[WildlifeReview] Tracking grazer %s at %s with roam radius %.0f; side/front clear score %.0f"),
				*GetNameSafe(WalkingCandidate), *WalkingCandidate->GetActorLocation().ToString(), WalkingCandidate->RoamRadius, BestScore);
			return;
		}
		if (Elapsed > 10.0)
		{
			UE_LOG(LogAshbound, Error, TEXT("[WildlifeReview] No grazer was found in a walk pose; fallback actor %s"), *GetNameSafe(AnyCandidate));
			if (AnyCandidate)
			{
				WildlifeReviewTarget = AnyCandidate;
				WildlifeReviewCamera = GetWorld()->SpawnActor<ACameraActor>();
				if (WildlifeReviewCamera.IsValid())
				{
					WildlifeReviewCamera->GetCameraComponent()->SetFieldOfView(55.f);
					SetViewTarget(WildlifeReviewCamera.Get());
					WildlifeReviewStage = 2;
					WildlifeReviewFrame = 0;
					WildlifeReviewStageStart = Now;
					return;
				}
			}
			bWildlifeReviewCapture = false;
			FPlatformMisc::RequestExit(false);
			return;
		}
		return;
	}
	AAshboundWildlife* Target = WildlifeReviewTarget.Get();
	ACameraActor* Camera = WildlifeReviewCamera.Get();
	if (!Target || !Camera)
	{
		UE_LOG(LogAshbound, Error, TEXT("[WildlifeReview] Tracking target or camera was lost"));
		bWildlifeReviewCapture = false;
		FPlatformMisc::RequestExit(false);
		return;
	}
	const bool bFrontView = WildlifeReviewStage == 3;
	const FVector Focus = Target->GetActorLocation() + FVector(0,0,90);
	const FVector CameraOffset = bFrontView
		? Target->GetActorForwardVector() * 500.f + Target->GetActorRightVector() * 180.f + FVector(0,0,-25.f)
		: -Target->GetActorRightVector() * 480.f + FVector(0,0,-30.f);
	const FVector Eye = Focus + CameraOffset;
	Camera->SetActorLocationAndRotation(Eye, (Focus - Eye).Rotation());
	if (WildlifeReviewStage == 2 || WildlifeReviewStage == 3)
	{
		if (WildlifeReviewFrame < 3 && Elapsed >= 0.25 + WildlifeReviewFrame * 0.45)
		{
			const FString Directory = FPaths::ProjectSavedDir() / TEXT("PresentationReview/Wildlife");
			IFileManager::Get().MakeDirectory(*Directory, true);
			const TCHAR* View = bFrontView ? TEXT("Front") : TEXT("Side");
			const FString Filename = Directory / FString::Printf(TEXT("%s_Grazer_%s_%02d.png"),
				*GetWorld()->GetMapName(), View, WildlifeReviewFrame);
			const UStaticMeshComponent* MeshComponent = Target->FindComponentByClass<UStaticMeshComponent>();
			const FString MeshName = MeshComponent && MeshComponent->GetStaticMesh()
				? MeshComponent->GetStaticMesh()->GetName() : TEXT("MissingMesh");
			FScreenshotRequest::RequestScreenshot(Filename, false, false);
			UE_LOG(LogAshbound, Display, TEXT("[WildlifeReview] Frame %s mesh=%s position=%s file=%s"),
				bFrontView ? TEXT("Front") : TEXT("Side"), *MeshName, *Target->GetActorLocation().ToString(), *Filename);
			++WildlifeReviewFrame;
		}
		if (Elapsed > 1.55)
		{
			if (WildlifeReviewStage == 2)
			{
				WildlifeReviewStage = 3;
				WildlifeReviewFrame = 0;
				WildlifeReviewStageStart = Now;
				UE_LOG(LogAshbound, Display, TEXT("[WildlifeReview] Switching to front view"));
				return;
			}
			UE_LOG(LogAshbound, Display, TEXT("[WildlifeReview] Complete; six frames saved"));
			bWildlifeReviewCapture = false;
			FPlatformMisc::RequestExit(false);
		}
	}
}

void AAshboundPlayerController::FocusReviewGuardian(AAshboundBossCharacter* Guardian)
{
	if (!Guardian || !FParse::Param(FCommandLine::Get(), TEXT("AshboundArtReview"))) { return; }
	if (!ReviewArtCamera.IsValid())
	{
		ReviewArtCamera = GetWorld()->SpawnActor<ACameraActor>();
	}
	if (!ReviewArtCamera.IsValid()) { return; }
	Guardian->GetCharacterMovement()->DisableMovement();
	const FVector Target = Guardian->GetActorLocation() + FVector(0, 0, 22);
	const FVector Eye = Target + Guardian->GetActorForwardVector() * 420 + FVector(0, 0, 65);
	ReviewArtCamera->SetActorLocationAndRotation(Eye, (Target - Eye).Rotation());
	SetViewTarget(ReviewArtCamera.Get());
}

void AAshboundPlayerController::TickFullAudit(float DeltaSeconds)
{
	if (!bFullAudit || !GetWorld()) { return; }
	const double Now = FPlatformTime::Seconds();
	const double Elapsed = Now - FullAuditStageStart;
	APawn* P = GetPawn();
	const FString OutDir = FPaths::ProjectSavedDir() / TEXT("FullAuditShots");
	IFileManager::Get().MakeDirectory(*OutDir, true);

	auto TakeShot = [this, &OutDir](const TCHAR* Name)
	{
		if (FullAuditShotStage == FullAuditStage) { return; }
		FScreenshotRequest::RequestScreenshot(OutDir / Name, true, false);
		FullAuditShotStage = FullAuditStage;
		UE_LOG(LogAshbound, Display, TEXT("[FullAudit] Shot %d: %s"), FullAuditStage, Name);
	};
	auto Advance = [this, Now]() { ++FullAuditStage; FullAuditStageStart = Now; };
	auto SetAuditCam = [this](const FVector& CamLoc, const FVector& LookAt)
	{
		if (!ReviewArtCamera.IsValid())
		{
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ReviewArtCamera = GetWorld()->SpawnActor<ACameraActor>(CamLoc, (LookAt - CamLoc).Rotation(), SP);
		}
		if (ReviewArtCamera.IsValid())
		{
			ReviewArtCamera->SetActorLocationAndRotation(CamLoc, (LookAt - CamLoc).Rotation());
			SetViewTarget(ReviewArtCamera.Get());
		}
	};
	auto FindBoss = [this](const TCHAR* SubStr) -> AAshboundBossCharacter*
	{
		for (TActorIterator<AAshboundBossCharacter> It(GetWorld()); It; ++It)
		{
			if (It->GetActorLabel().Contains(SubStr) || It->BossDisplayName.ToString().Contains(SubStr))
			{
				return *It;
			}
		}
		return nullptr;
	};

	if (FullAuditStage == 0)
	{
		if (P) { P->SetCanBeDamaged(false); }
		if (Elapsed > 2.2) { TakeShot(TEXT("01_title_menu.png")); }
		if (Elapsed > 3.2) { bAct1PendingAfterTitle = false; CloseMenu(); Advance(); }
	}
	else if (FullAuditStage == 1)
	{
		if (P) { P->SetCanBeDamaged(false); }
		if (Elapsed > 4.0) { TakeShot(TEXT("02_spawn_hud_back.png")); }
		if (Elapsed > 4.8) { Advance(); }
	}
	else if (FullAuditStage == 2)
	{
		if (P && Elapsed < 0.15)
		{
			const FVector Loc = P->GetActorLocation();
			const FVector Fwd = P->GetActorForwardVector();
			SetAuditCam(Loc + Fwd * 230.0f + FVector(0, 0, -25.0f), Loc + FVector(0, 0, -45.0f));
		}
		if (Elapsed > 0.7) { TakeShot(TEXT("03_legs_idle_front.png")); }
		if (Elapsed > 1.3) { Advance(); }
	}
	else if (FullAuditStage == 3)
	{
		if (P && Elapsed < 0.15)
		{
			const FVector Loc = P->GetActorLocation();
			const FVector Rgt = P->GetActorRightVector();
			SetAuditCam(Loc + Rgt * 220.0f + FVector(0, 0, -22.0f), Loc + FVector(0, 0, -42.0f));
		}
		if (Elapsed > 0.7) { TakeShot(TEXT("04_legs_idle_side.png")); }
		if (Elapsed > 1.3) { if (P) { SetViewTarget(P); } Advance(); }
	}
	else if (FullAuditStage == 4)
	{
		if (P && Elapsed < 0.85) { P->AddMovementInput(P->GetActorForwardVector(), 1.0f); }
		if (Elapsed > 0.55) { TakeShot(TEXT("05_legs_running.png")); }
		if (Elapsed > 1.15) { Advance(); }
	}
	else if (FullAuditStage == 5)
	{
		if (!bWorldMapVisible && Elapsed < 0.25) { ToggleWorldMap(); }
		if (Elapsed > 0.9) { TakeShot(TEXT("06_world_map_atlas.png")); }
		if (Elapsed > 1.6) { CloseWorldMap(); Advance(); }
	}
	else if (FullAuditStage == 6)
	{
		if (!bInventoryVisible && Elapsed < 0.25) { ToggleInventory(); }
		if (Elapsed > 0.9) { TakeShot(TEXT("07_inventory_relics.png")); }
		if (Elapsed > 1.6) { CloseInventory(); Advance(); }
	}
	else if (FullAuditStage == 7)
	{
		if (!bMenuVisible && Elapsed < 0.25) { OpenPauseMenu(); }
		if (Elapsed > 0.9) { TakeShot(TEXT("08_pause_menu.png")); }
		if (Elapsed > 1.6) { CloseMenu(); Advance(); }
	}
	else if (FullAuditStage == 8)
	{
		if (FullAuditActionStage != 8)
		{
			if (AAshboundBossCharacter* B = FindBoss(TEXT("MALAKOR")))
			{
				if (UCombatAIComponent* AI = B->GetCombatAIComponent()) { AI->SetCinematicPaused(true); }
			}
			const bool bOK = FastTravelToWorldLocation(FVector2D(-520.0, -480.0), FText::FromString(TEXT("Ruined Gate")));
			UE_LOG(LogAshbound, Display, TEXT("[FullAudit] FastTravel Ruined Gate=%d"), bOK ? 1 : 0);
			FullAuditActionStage = 8;
		}
		if (!bFastTravelInProgress && Elapsed > 2.4)
		{
			if (AAshboundBossCharacter* B = FindBoss(TEXT("MALAKOR")))
			{
				const FVector BL = B->GetActorLocation();
				const FVector Fwd = B->GetActorForwardVector();
				SetAuditCam(BL + Fwd * 390.0f + FVector(0, 0, 75.0f), BL + FVector(0, 0, 65.0f));
			}
		}
		if (!bFastTravelInProgress && Elapsed > 3.6) { TakeShot(TEXT("09_fast_travel_crossroads.png")); }
		if (!bFastTravelInProgress && Elapsed > 4.2) { Advance(); }
	}
	else if (FullAuditStage == 9)
	{
		if (FullAuditActionStage != 9)
		{
			if (AAshboundBossCharacter* B = FindBoss(TEXT("VAEL")))
			{
				if (UCombatAIComponent* AI = B->GetCombatAIComponent()) { AI->SetCinematicPaused(true); }
			}
			const bool bFT = FastTravelToWorldLocation(FVector2D(-11650.0, 10600.0), FText::FromString(TEXT("Hollow Grove Sanctuary")));
			UE_LOG(LogAshbound, Display, TEXT("[FullAudit] FastTravel Hollow Grove=%d"), bFT ? 1 : 0);
			FullAuditActionStage = 9;
		}
		else if (!bFastTravelInProgress && Elapsed > 2.4)
		{
			if (AAshboundBossCharacter* B = FindBoss(TEXT("VAEL")))
			{
				const FVector BL = B->GetActorLocation();
				const FVector Fwd = B->GetActorForwardVector();
				SetAuditCam(BL + Fwd * 340.0f + FVector(0, 0, 65.0f), BL + FVector(0, 0, 55.0f));
			}
		}
		if (!bFastTravelInProgress && Elapsed > 3.6) { TakeShot(TEXT("10_boss_vael_grove.png")); }
		if (!bFastTravelInProgress && Elapsed > 4.2) { Advance(); }
	}
	else if (FullAuditStage == 10)
	{
		if (FullAuditActionStage != 10)
		{
			if (AAshboundBossCharacter* B = FindBoss(TEXT("ORUN")))
			{
				if (UCombatAIComponent* AI = B->GetCombatAIComponent()) { AI->SetCinematicPaused(true); }
			}
			const bool bFT = FastTravelToWorldLocation(FVector2D(11550.0, -9750.0), FText::FromString(TEXT("Cinder Foundry Gate")));
			UE_LOG(LogAshbound, Display, TEXT("[FullAudit] FastTravel Cinder Foundry=%d"), bFT ? 1 : 0);
			FullAuditActionStage = 10;
		}
		else if (!bFastTravelInProgress && Elapsed > 2.4)
		{
			if (AAshboundBossCharacter* B = FindBoss(TEXT("ORUN")))
			{
				const FVector BL = B->GetActorLocation();
				const FVector Fwd = B->GetActorForwardVector();
				SetAuditCam(BL + Fwd * 390.0f + FVector(0, 0, 80.0f), BL + FVector(0, 0, 65.0f));
			}
		}
		if (!bFastTravelInProgress && Elapsed > 3.6) { TakeShot(TEXT("11_boss_orun_foundry.png")); }
		if (!bFastTravelInProgress && Elapsed > 4.2) { Advance(); }
	}
	else if (FullAuditStage == 11)
	{
		if (FullAuditActionStage != 11)
		{
			if (AAshboundBossCharacter* B = FindBoss(TEXT("ITHREN")))
			{
				if (UCombatAIComponent* AI = B->GetCombatAIComponent()) { AI->SetCinematicPaused(true); }
			}
			const bool bFT = FastTravelToWorldLocation(FVector2D(10550.0, 11400.0), FText::FromString(TEXT("Hollow Citadel Steps")));
			UE_LOG(LogAshbound, Display, TEXT("[FullAudit] FastTravel Hollow Citadel=%d"), bFT ? 1 : 0);
			FullAuditActionStage = 11;
		}
		else if (!bFastTravelInProgress && Elapsed > 2.4)
		{
			if (AAshboundBossCharacter* B = FindBoss(TEXT("ITHREN")))
			{
				const FVector BL = B->GetActorLocation();
				const FVector Fwd = B->GetActorForwardVector();
				SetAuditCam(BL + Fwd * 450.0f + FVector(0, 0, 95.0f), BL + FVector(0, 0, 80.0f));
			}
		}
		if (!bFastTravelInProgress && Elapsed > 3.6) { TakeShot(TEXT("12_boss_ithren_citadel.png")); }
		if (!bFastTravelInProgress && Elapsed > 4.2) { Advance(); }
	}
	else if (FullAuditStage == 12)
	{
		if (FullAuditActionStage != 12)
		{
			SetAuditCam(FVector(-11250.0f, -10420.0f, 125.0f), FVector(-11580.0f, -10680.0f, 55.0f));
			FullAuditActionStage = 12;
		}
		if (Elapsed > 0.9) { TakeShot(TEXT("13_spawn_refuge_idol.png")); }
		if (Elapsed > 1.5) { Advance(); }
	}
	else if (FullAuditStage == 13)
	{
		if (FullAuditActionStage != 13)
		{
			for (TActorIterator<ASculptorsIdol> It(GetWorld()); It; ++It)
			{
				if (It->GraceId == TEXT("Grace_Crossroads"))
				{
					const FVector IL = It->GetActorLocation();
					SetAuditCam(IL + FVector(210.0f, -210.0f, 95.0f), IL + FVector(0.0f, 0.0f, 48.0f));
					It->IgniteGrace(Cast<AAshboundCharacter>(P));
					break;
				}
			}
			FullAuditActionStage = 13;
		}
		if (Elapsed > 0.5) { TakeShot(TEXT("14_grace_ignite_unlock.png")); }
		if (Elapsed > 1.5) { Advance(); }
	}
	else if (FullAuditStage == 14)
	{
		if (FullAuditActionStage != 14)
		{
			SetAuditCam(FVector(-5850.0f, -5050.0f, 440.0f), FVector(-6450.0f, -5650.0f, 175.0f));
			FullAuditActionStage = 14;
		}
		if (Elapsed > 0.9) { TakeShot(TEXT("15_camp_and_chest.png")); }
		if (Elapsed > 1.5) { Advance(); }
	}
	else if (FullAuditStage == 15)
	{
		if (FullAuditActionStage != 15)
		{
			if (AAshboundBossCharacter* B = FindBoss(TEXT("VAEL")))
			{
				if (P)
				{
					P->SetActorLocation(B->GetActorLocation() + FVector(420.0f, -420.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				}
				TryPlayGuardianIntroCutscene(B, TEXT("GroveGuardian"));
			}
			FullAuditActionStage = 15;
		}
		if (Elapsed > 1.2) { TakeShot(TEXT("16_cutscene_vael_grove.png")); }
		if (Elapsed > 1.8) { SkipActiveCutscene(); Advance(); }
	}
	else if (FullAuditStage == 16)
	{
		if (FullAuditActionStage != 16)
		{
			if (AAshboundBossCharacter* B = FindBoss(TEXT("ORUN")))
			{
				if (P)
				{
					P->SetActorLocation(B->GetActorLocation() + FVector(-440.0f, 440.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				}
				TryPlayGuardianIntroCutscene(B, TEXT("FoundryGuardian"));
			}
			FullAuditActionStage = 16;
		}
		if (Elapsed > 1.2) { TakeShot(TEXT("17_cutscene_orun_foundry.png")); }
		if (Elapsed > 1.8) { SkipActiveCutscene(); Advance(); }
	}
	else if (FullAuditStage == 17)
	{
		if (FullAuditActionStage != 17)
		{
			if (AAshboundBossCharacter* B = FindBoss(TEXT("ITHREN")))
			{
				if (P)
				{
					P->SetActorLocation(B->GetActorLocation() + FVector(-460.0f, -460.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				}
				TryPlayGuardianIntroCutscene(B, TEXT("CitadelGuardian"));
			}
			FullAuditActionStage = 17;
		}
		if (Elapsed > 1.2) { TakeShot(TEXT("18_cutscene_ithren_citadel.png")); }
		if (Elapsed > 1.8) { SkipActiveCutscene(); if (P) { SetViewTarget(P); } Advance(); }
	}
	else if (FullAuditStage == 18)
	{
		if (FullAuditActionStage != 18)
		{
			AAshboundBossCharacter* Kaelen = FindBoss(TEXT("KAELEN"));
			if (Kaelen)
			{
				if (UCombatAIComponent* AI = Kaelen->GetCombatAIComponent()) { AI->SetCinematicPaused(true); }
				const FVector BL = Kaelen->GetActorLocation();
				const FVector Fwd = Kaelen->GetActorForwardVector();
				if (P) { P->SetActorLocation(BL + Fwd * 420.0f, false, nullptr, ETeleportType::TeleportPhysics); }
				SetAuditCam(BL + Fwd * 360.0f + FVector(0.0f, 0.0f, 75.0f), BL + FVector(0.0f, 0.0f, 60.0f));
			}
			else
			{
				FHitResult Hit;
				FCollisionQueryParams QP(SCENE_QUERY_STAT(AuditKaelen), false, P);
				const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, FVector(-17200.0, 2200.0, 20000.0), FVector(-17200.0, 2200.0, -20000.0), ECC_WorldStatic, QP);
				const FVector BaseLoc = bHit ? Hit.ImpactPoint : FVector(-17200.0, 2200.0, 120.0);
				SetAuditCam(BaseLoc + FVector(380.0f, -260.0f, 165.0f), BaseLoc + FVector(0.0f, 0.0f, 70.0f));
			}
			FullAuditActionStage = 18;
		}
		if (Elapsed > 1.1) { TakeShot(TEXT("19_miniboss_kaelen_mossroot.png")); }
		if (Elapsed > 1.7) { if (P) { SetViewTarget(P); } Advance(); }
	}
	else if (FullAuditStage == 19)
	{
		if (FullAuditActionStage != 19)
		{
			AAshboundBossCharacter* Aldric = FindBoss(TEXT("ALDRIC"));
			if (Aldric)
			{
				if (UCombatAIComponent* AI = Aldric->GetCombatAIComponent()) { AI->SetCinematicPaused(true); }
				const FVector BL = Aldric->GetActorLocation();
				const FVector Fwd = Aldric->GetActorForwardVector();
				if (P) { P->SetActorLocation(BL + Fwd * 440.0f, false, nullptr, ETeleportType::TeleportPhysics); }
				SetAuditCam(BL + Fwd * 380.0f + FVector(0.0f, 0.0f, 80.0f), BL + FVector(0.0f, 0.0f, 65.0f));
			}
			else
			{
				FHitResult Hit;
				FCollisionQueryParams QP(SCENE_QUERY_STAT(AuditAldric), false, P);
				const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, FVector(6800.0, 6800.0, 20000.0), FVector(6800.0, 6800.0, -20000.0), ECC_WorldStatic, QP);
				const FVector BaseLoc = bHit ? Hit.ImpactPoint : FVector(6800.0, 6800.0, 120.0);
				SetAuditCam(BaseLoc + FVector(-380.0f, -260.0f, 170.0f), BaseLoc + FVector(0.0f, 0.0f, 75.0f));
			}
			FullAuditActionStage = 19;
		}
		if (Elapsed > 1.1) { TakeShot(TEXT("20_miniboss_aldric_citadel.png")); }
		if (Elapsed > 1.7) { if (P) { SetViewTarget(P); } Advance(); }
	}
	else if (FullAuditStage == 20)
	{
		if (FullAuditActionStage != 20)
		{
			if (AAshboundBossCharacter* Vael = FindBoss(TEXT("VAEL")))
			{
				if (AAshboundCharacter* PCChar = Cast<AAshboundCharacter>(P))
				{
					PCChar->ClearLockOn();
					const FVector BL = Vael->GetActorLocation();
					const FVector Fwd = Vael->GetActorForwardVector().GetSafeNormal2D();
					const FVector StandLoc = BL + (Fwd.IsNearlyZero() ? FVector(560.0f, 0.0f, 0.0f) : Fwd * 560.0f);
					PCChar->SetActorLocation(StandLoc, false, nullptr, ETeleportType::TeleportPhysics);
					const FRotator FaceBoss = (BL - StandLoc).Rotation();
					PCChar->SetActorRotation(FRotator(0.0f, FaceBoss.Yaw, 0.0f));
					SetControlRotation(FRotator(-8.0f, FaceBoss.Yaw, 0.0f));
					SetViewTarget(PCChar);
					if (UCombatAIComponent* AI = Vael->GetCombatAIComponent())
					{
						AI->SetCinematicPaused(false);
						AI->ActivateEncounter(PCChar);
					}
				}
			}
			FullAuditActionStage = 20;
		}
		if (Elapsed > 1.1) { TakeShot(TEXT("21_active_boss_hud.png")); }
		if (Elapsed > 1.7) { Advance(); }
	}
	else if (FullAuditStage == 21)
	{
		if (FullAuditActionStage != 21)
		{
			if (AAshboundBossCharacter* Orun = FindBoss(TEXT("ORUN")))
			{
				if (UCombatAIComponent* AI = Orun->GetCombatAIComponent()) { AI->SetCinematicPaused(true); }
				const FVector BL = Orun->GetActorLocation();
				if (P) { P->SetActorLocation(BL + FVector(-480.0f, 480.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics); }
				const FVector DirFromCenter = FVector2D(BL.X, BL.Y).IsNearlyZero() ? FVector(1.0f, -1.0f, 0.0f).GetSafeNormal() : FVector(BL.X, BL.Y, 0.0f).GetSafeNormal();
				const FVector CamLoc = BL - DirFromCenter * 820.0f + FVector(-220.0f, 220.0f, 240.0f);
				const FVector LookLoc = BL + DirFromCenter * 220.0f + FVector(0.0f, 0.0f, 95.0f);
				SetAuditCam(CamLoc, LookLoc);
			}
			else
			{
				SetAuditCam(FVector(10700.0f, -8900.0f, 280.0f), FVector(11900.0f, -10100.0f, 120.0f));
			}
			FullAuditActionStage = 21;
		}
		if (Elapsed > 1.1) { TakeShot(TEXT("22_foundry_arena_wide.png")); }
		if (Elapsed > 1.7) { if (P) { SetViewTarget(P); } Advance(); }
	}
	else
	{
		UE_LOG(LogAshbound, Display, TEXT("[FullAudit] COMPLETE — 22 live-game PIE screenshots saved to %s"), *OutDir);
		bFullAudit = false;
		FPlatformMisc::RequestExit(false);
	}
}

void AAshboundPlayerController::TickNewFeatureAudit(float DeltaSeconds)
{
	if (!bNewFeatureAudit || !GetWorld()) { return; }
	const double Now = FPlatformTime::Seconds();
	const double Elapsed = Now - NewAuditStageStart;
	const FString OutDir = FPaths::ProjectSavedDir() / TEXT("NewFeatureAudit");
	IFileManager::Get().MakeDirectory(*OutDir, true);
	auto TakeShot = [&](const TCHAR* Name)
	{
		if (NewAuditShotStage == NewAuditStage) { return; }
		NewAuditShotStage = NewAuditStage;
		FScreenshotRequest::RequestScreenshot(OutDir / Name, true, false);
		UE_LOG(LogAshbound, Display, TEXT("[NewAudit] Shot %d: %s"), NewAuditStage, Name);
	};
	auto Advance = [&]() { ++NewAuditStage; NewAuditStageStart = Now; };
	auto SetAuditCam = [&](const FVector& Eye, const FVector& LookAt, float FOV = 62.0f)
	{
		if (!ReviewArtCamera.IsValid()) { ReviewArtCamera = GetWorld()->SpawnActor<ACameraActor>(); }
		if (ReviewArtCamera.IsValid())
		{
			ReviewArtCamera->GetCameraComponent()->SetFieldOfView(FOV);
			ReviewArtCamera->SetActorLocationAndRotation(Eye, (LookAt - Eye).Rotation());
			SetViewTarget(ReviewArtCamera.Get());
		}
	};
	auto TraceGround = [&](double X, double Y) -> FVector
	{
		FHitResult Hit;
		FCollisionQueryParams QP(SCENE_QUERY_STAT(NewAuditGnd), false, GetPawn());
		if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(X, Y, 15000.0), FVector(X, Y, -5000.0), ECC_WorldStatic, QP))
		{
			return Hit.ImpactPoint;
		}
		UE_LOG(LogAshbound, Warning, TEXT("[NewAudit] TraceGround missed at (%.0f, %.0f); falling back to Z=400."), X, Y);
		return FVector(X, Y, 400.0);
	};
	auto FindCreature = [&](const TCHAR* SubStr) -> AAshboundCreatureBoss*
	{
		for (TActorIterator<AAshboundCreatureBoss> It(GetWorld()); It; ++It)
		{
			if (It->DisplayName.ToString().ToUpper().Contains(SubStr)) { return *It; }
		}
		return nullptr;
	};

	AAshboundCharacter* PCChar = Cast<AAshboundCharacter>(GetPawn());
	if (NewAuditStage == 0)
	{
		// Wait long enough for initial shader/texture/MDF streaming so frame 1 captures finished warhorse & UI icons.
		if (Elapsed > 6.5)
		{
			CloseMenu();
			if (PCChar) { PCChar->ToggleHorseMount(); }
			Advance();
		}
	}
	else if (NewAuditStage == 1) // Horse Idle SIDE
	{
		if (NewAuditActionStage != 1 && PCChar && PCChar->GetActiveMount())
		{
			AAshboundHorseMount* H = PCChar->GetActiveMount();
			const FVector P = H->GetActorLocation();
			const FVector R = H->GetActorRightVector();
			SetAuditCam(P + R * 485.0f + FVector(0, 0, 95.0f), P + FVector(0, 0, 75.0f), 56.0f);
			NewAuditActionStage = 1;
		}
		if (Elapsed > 1.8) { TakeShot(TEXT("23_horse_idle_side.png")); }
		if (Elapsed > 2.3) { Advance(); }
	}
	else if (NewAuditStage == 2) // Horse Idle FRONT-3/4
	{
		if (NewAuditActionStage != 2 && PCChar && PCChar->GetActiveMount())
		{
			AAshboundHorseMount* H = PCChar->GetActiveMount();
			const FVector P = H->GetActorLocation();
			SetAuditCam(P + H->GetActorForwardVector() * 440.0f + H->GetActorRightVector() * 260.0f + FVector(0, 0, 115.0f), P + FVector(0, 0, 80.0f), 56.0f);
			NewAuditActionStage = 2;
		}
		if (Elapsed > 0.9) { TakeShot(TEXT("24_horse_idle_front.png")); }
		if (Elapsed > 1.4) { Advance(); }
	}
	else if (NewAuditStage == 3) // Horse Idle BACK-3/4
	{
		if (NewAuditActionStage != 3 && PCChar && PCChar->GetActiveMount())
		{
			AAshboundHorseMount* H = PCChar->GetActiveMount();
			const FVector P = H->GetActorLocation();
			SetAuditCam(P - H->GetActorForwardVector() * 465.0f - H->GetActorRightVector() * 235.0f + FVector(0, 0, 125.0f), P + FVector(0, 0, 75.0f), 56.0f);
			NewAuditActionStage = 3;
		}
		if (Elapsed > 0.9) { TakeShot(TEXT("25_horse_idle_back.png")); }
		if (Elapsed > 1.4) { Advance(); }
	}
	else if (NewAuditStage == 4) // Horse GALLOP
	{
		if (PCChar && PCChar->GetActiveMount())
		{
			AAshboundHorseMount* H = PCChar->GetActiveMount();
			if (NewAuditActionStage != 4)
			{
				H->SetGallopHeld(true);
				SetViewTarget(PCChar);
				NewAuditActionStage = 4;
			}
			H->SetGallopHeld(true);
			H->FeedMoveInput(0.0f, 1.0f, GetControlRotation());
		}
		if (Elapsed > 0.9 && NewAuditActionStage == 4)
		{
			NewAuditActionStage = 44;
			if (PCChar && PCChar->GetActiveMount())
			{
				AAshboundHorseMount* H = PCChar->GetActiveMount();
				UE_LOG(LogAshbound, Display, TEXT("[NewAudit] HorseGallop speed=%.0f cm/s galloping=%d loc=%s"),
					H->GetVelocity().Size2D(), H->IsGalloping() ? 1 : 0, *H->GetActorLocation().ToString());
			}
			TakeShot(TEXT("26_horse_gallop.png"));
		}
		if (Elapsed > 1.4) { Advance(); }
	}
	else if (NewAuditStage == 5) // Horse DOUBLE JUMP
	{
		if (PCChar && PCChar->GetActiveMount())
		{
			AAshboundHorseMount* H = PCChar->GetActiveMount();
			if (NewAuditActionStage != 5) { H->TriggerMountJump(); NewAuditActionStage = 5; }
			if (Elapsed > 0.35 && NewAuditActionStage == 5) { H->TriggerMountJump(); NewAuditActionStage = 55; }
			H->FeedMoveInput(0.0f, 1.0f, GetControlRotation());
		}
		if (Elapsed > 0.6) { TakeShot(TEXT("27_horse_double_jump.png")); }
		if (Elapsed > 1.1) { if (PCChar && PCChar->IsMounted()) { PCChar->ToggleHorseMount(); } Advance(); }
	}
	else if (NewAuditStage == 6) // Ashwing Drake boss wide + Boss Bar
	{
		if (NewAuditActionStage != 6)
		{
			if (AAshboundCreatureBoss* Drake = FindCreature(TEXT("ASHWING")))
			{
				const FVector DL = Drake->GetActorLocation();
				if (PCChar)
				{
					PCChar->SetActorLocation(DL + Drake->GetActorForwardVector() * 1250.0f, false, nullptr, ETeleportType::TeleportPhysics);
					Drake->ReceiveCreatureDamage(PCChar, 1.0f, 0.0f, DL);
				}
				SetAuditCam(DL + Drake->GetActorForwardVector() * 1350.0f + Drake->GetActorRightVector() * 720.0f + FVector(0, 0, 290.0f), DL + FVector(0, 0, 180.0f), 68.0f);
			}
			NewAuditActionStage = 6;
		}
		if (Elapsed > 1.5) { TakeShot(TEXT("28_boss_ashwing_drake.png")); }
		if (Elapsed > 2.1) { Advance(); }
	}
	else if (NewAuditStage == 7) // Vexis Spider Queen boss
	{
		if (NewAuditActionStage != 7)
		{
			if (AAshboundCreatureBoss* Spider = FindCreature(TEXT("VEXIS")))
			{
				const FVector SL = Spider->GetActorLocation();
				if (PCChar)
				{
					PCChar->SetActorLocation(SL + Spider->GetActorForwardVector() * 1150.0f, false, nullptr, ETeleportType::TeleportPhysics);
					Spider->ReceiveCreatureDamage(PCChar, 1.0f, 0.0f, SL);
				}
				SetAuditCam(SL + Spider->GetActorForwardVector() * 1240.0f + Spider->GetActorRightVector() * 580.0f + FVector(0, 0, 320.0f), SL + FVector(0, 0, 85.0f), 66.0f);
			}
			NewAuditActionStage = 7;
		}
		if (Elapsed > 1.2) { TakeShot(TEXT("29_boss_vexis_spider.png")); }
		if (Elapsed > 1.8) { Advance(); }
	}
	else if (NewAuditStage == 8) // Wolfhold Barracks + Fenrir Alpha + Dire Wolves
	{
		if (NewAuditActionStage != 8)
		{
			if (PCChar)
			{
				if (PCChar->GetPostureComponent()) { PCChar->GetPostureComponent()->RestoreAll(); }
				const FVector SafeP = TraceGround(19500.0, 12500.0);
				PCChar->SetActorLocation(SafeP + FVector(0, 0, 120.0f), false, nullptr, ETeleportType::TeleportPhysics);
			}
			const FVector G = TraceGround(23500.0, 12500.0);
			SetAuditCam(G + FVector(-1480.0f, -260.0f, 210.0f), G + FVector(120.0f, 140.0f, 105.0f), 68.0f);
			NewAuditActionStage = 8;
		}
		if (Elapsed > 1.2) { TakeShot(TEXT("30_wolfhold_barracks_wolves.png")); }
		if (Elapsed > 1.8) { Advance(); }
	}
	else if (NewAuditStage == 9) // Ironhold Granite Watchtower + guards + breakables
	{
		if (NewAuditActionStage != 9)
		{
			if (PCChar && PCChar->GetPostureComponent()) { PCChar->GetPostureComponent()->RestoreAll(); }
			if (PCChar) { PCChar->ClearLockOn(); }
			const FVector G = TraceGround(24000.0, -22000.0);
			if (PCChar) { PCChar->SetActorLocation(G + FVector(-1400.0f, 1200.0f, 120.0f), false, nullptr, ETeleportType::TeleportPhysics); }
			SetAuditCam(G + FVector(-900.0f, 1150.0f, 380.0f), G + FVector(420.0f, -380.0f, 380.0f), 66.0f);
			NewAuditActionStage = 9;
		}
		if (Elapsed > 1.2) { TakeShot(TEXT("31_ironhold_watchtower.png")); }
		if (Elapsed > 1.8) { Advance(); }
	}
	else if (NewAuditStage == 10) // Shattered Causeway Bell + Spirit Spring
	{
		if (NewAuditActionStage != 10)
		{
			if (PCChar && PCChar->GetPostureComponent()) { PCChar->GetPostureComponent()->RestoreAll(); }
			if (PCChar) { PCChar->ClearLockOn(); }
			const FVector G = TraceGround(1000.0, 25500.0);
			if (PCChar) { PCChar->SetActorLocation(G + FVector(-1000.0f, -1800.0f, 120.0f), false, nullptr, ETeleportType::TeleportPhysics); }
			SetAuditCam(G + FVector(-520.0f, -1550.0f, 340.0f), G + FVector(0.0f, 0.0f, 180.0f), 66.0f);
			NewAuditActionStage = 10;
		}
		if (Elapsed > 1.2) { TakeShot(TEXT("32_causeway_bell_spring.png")); }
		if (Elapsed > 1.8) { Advance(); }
	}
	else if (NewAuditStage == 11) // Expanded 44k World Map Atlas
	{
		if (!bWorldMapVisible && Elapsed < 0.25) { ToggleWorldMap(); }
		if (Elapsed > 0.9) { TakeShot(TEXT("33_expanded_world_map.png")); }
		if (Elapsed > 1.5) { CloseWorldMap(); Advance(); }
	}
	else if (NewAuditStage == 12) // Ash Refuge complete Avonmere medieval houses check
	{
		if (NewAuditActionStage != 12)
		{
			if (PCChar) { PCChar->ClearLockOn(); }
			const FVector G = TraceGround(-12000.0, -11000.0);
			if (PCChar) { PCChar->SetActorLocation(G + FVector(0.0f, 0.0f, 120.0f), false, nullptr, ETeleportType::TeleportPhysics); }
			SetAuditCam(G + FVector(380.0f, 680.0f, 320.0f), G + FVector(-1450.0f, -1450.0f, 260.0f), 68.0f);
			NewAuditActionStage = 12;
		}
		if (Elapsed > 1.2) { TakeShot(TEXT("34_ash_refuge_houses.png")); }
		if (Elapsed > 1.8) { Advance(); }
	}
	else if (NewAuditStage == 13) // Spirit Spring translucent teal ring (no white pancake!)
	{
		if (NewAuditActionStage != 13)
		{
			if (PCChar && PCChar->GetPostureComponent() && !PCChar->GetPostureComponent()->IsAlive())
			{
				PCChar->GetPostureComponent()->RestoreAll();
				if (UCombatStateComponent* CS = PCChar->GetCombatStateComponent()) { CS->NotifyResurrected(); }
			}
			const FVector G = TraceGround(-21800.0, -400.0);
			SetAuditCam(G + FVector(560.0f, 520.0f, 340.0f), G + FVector(0.0f, 0.0f, 40.0f), 64.0f);
			NewAuditActionStage = 13;
		}
		if (Elapsed > 1.2) { TakeShot(TEXT("35_spirit_spring.png")); }
		if (Elapsed > 1.8) { Advance(); }
	}
	else if (NewAuditStage == 14) // Verify Player_SprintSlash stays on top of ground (zero pelvis sink!)
	{
		static bool bStage14SlashStarted = false;
		if (NewAuditActionStage != 14 && NewAuditActionStage != 144)
		{
			bStage14SlashStarted = false;
			if (PCChar)
			{
				if (PCChar->GetPostureComponent()) { PCChar->GetPostureComponent()->RestoreAll(); }
				if (UCombatStateComponent* CS = PCChar->GetCombatStateComponent()) { CS->NotifyResurrected(); }
				if (PCChar->GetActiveMount()) { PCChar->ToggleHorseMount(); }
				const FVector G = TraceGround(-12000.0, -11000.0);
				PCChar->SetActorLocationAndRotation(G + FVector(0, 0, 98.0f), FRotator(0.0f, 45.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				if (UCombatStateComponent* CS = PCChar->GetCombatStateComponent())
				{
					bStage14SlashStarted = CS->TryStartAttackById(TEXT("Player_SprintSlash"));
				}
				if (!bStage14SlashStarted)
				{
					UE_LOG(LogAshbound, Error, TEXT("[NewAudit] SprintSlash failed to start!"));
				}
				SetAuditCam(G + FVector(-340.0f, 280.0f, 155.0f), G + FVector(0.0f, 0.0f, 95.0f), 62.0f);
			}
			NewAuditActionStage = 14;
		}
		if (Elapsed > 0.35 && NewAuditActionStage == 14)
		{
			NewAuditActionStage = 144;
			if (bStage14SlashStarted && PCChar && PCChar->GetMesh())
			{
				UE_LOG(LogAshbound, Display, TEXT("[NewAudit] SprintSlash pelvisZ=%.1f actorZ=%.1f"),
					PCChar->GetMesh()->GetSocketLocation(TEXT("pelvis")).Z, PCChar->GetActorLocation().Z);
				TakeShot(TEXT("36_sprint_slash_grounded.png"));
			}
		}
		if (Elapsed > 1.1) { Advance(); }
	}
	else if (NewAuditStage == 15) // Verify mounted slash keeps legs locked in stirrups (upper-body only!)
	{
		if (NewAuditActionStage != 15 && NewAuditActionStage != 155)
		{
			if (PCChar)
			{
				if (PCChar->GetPostureComponent()) { PCChar->GetPostureComponent()->RestoreAll(); }
				if (UCombatStateComponent* CS = PCChar->GetCombatStateComponent()) { CS->NotifyResurrected(); }
				const FVector G = TraceGround(-12000.0, -11000.0);
				PCChar->SetActorLocationAndRotation(G + FVector(0, 0, 98.0f), FRotator(0.0f, 0.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				if (!PCChar->GetActiveMount()) { PCChar->ToggleHorseMount(); }
				SetAuditCam(G + FVector(120.0f, 340.0f, 175.0f), G + FVector(0.0f, 0.0f, 145.0f), 62.0f);
			}
			NewAuditActionStage = 15;
		}
		if (Elapsed > 0.45 && NewAuditActionStage == 15)
		{
			if (PCChar && PCChar->GetActiveMount())
			{
				PCChar->GetActiveMount()->TriggerMountedSlash(true);
				NewAuditActionStage = 155;
			}
			else
			{
				UE_LOG(LogAshbound, Error, TEXT("[NewAudit] MountedSlash failed: player is not mounted"));
				NewAuditActionStage = 156;
			}
		}
		if (Elapsed > 0.72 && NewAuditActionStage == 155)
		{
			TakeShot(TEXT("37_mounted_slash_upperbody.png"));
			NewAuditActionStage = 156;
		}
		if (Elapsed > 1.2) { Advance(); }
	}
	else
	{
		UE_LOG(LogAshbound, Display, TEXT("[NewAudit] COMPLETE — 12 live screenshots saved to %s"), *OutDir);
		bNewFeatureAudit = false;
		FPlatformMisc::RequestExit(false);
	}
}

void AAshboundPlayerController::TickRouteReview(float DeltaSeconds)
{
	if (!bRouteReview || !GetWorld()) { return; }
	const double Now = FPlatformTime::Seconds();
	const double Elapsed = Now - RouteReviewStageStart;
	const bool bCapture = FParse::Param(FCommandLine::Get(), TEXT("AshboundReviewScreenshots"));
	if (bCapture && (RouteReviewStage == 0 || RouteReviewStage == 1 ||
		(IsOpenWorldMap() && RouteReviewStage >= 4 && RouteReviewStage <= 6) ||
		(IsOpenWorldMap() && RouteReviewStage >= 7 && RouteReviewStage <= 8 && FParse::Param(FCommandLine::Get(), TEXT("AshboundExplorationReview"))) ||
		(RouteReviewStage == 3 && FParse::Param(FCommandLine::Get(), TEXT("AshboundArtReview")))) &&
		Elapsed > 0.75 && RouteReviewCaptureStage != RouteReviewStage)
	{
		const FString Directory = FPaths::ProjectSavedDir() / TEXT("RouteReviewImages");
		IFileManager::Get().MakeDirectory(*Directory, true);
		const FString Filename = Directory / FString::Printf(TEXT("%s_Stage%d.png"), *GetWorld()->GetMapName(), RouteReviewStage);
		FScreenshotRequest::RequestScreenshot(Filename, true, false);
		RouteReviewCaptureStage = RouteReviewStage;
	}
	APawn* ReviewPawn = GetPawn();
	auto Check = [this](bool bCondition, const TCHAR* Description)
	{
		bRouteReviewPassed &= bCondition;
		UE_LOG(LogAshbound, Display, TEXT("[RouteReview] %s: %s"), Description, bCondition ? TEXT("PASS") : TEXT("FAIL"));
	};
	auto Advance = [this, Now]() { ++RouteReviewStage; RouteReviewStageStart = Now; };
	auto VisitSite = [this, ReviewPawn, &Check](FVector2D XY, float Yaw)
	{
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ExplorationReview), false, ReviewPawn);
		const bool bGround = GetWorld()->LineTraceSingleByChannel(Hit, FVector(XY.X,XY.Y,50000), FVector(XY.X,XY.Y,-50000), ECC_Pawn, Query);
		Check(ReviewPawn && bGround, TEXT("Exploration review site has ground"));
		if (ReviewPawn && bGround)
		{
			SetViewTarget(ReviewPawn);
			ReviewPawn->SetActorLocation(Hit.ImpactPoint + FVector(0,0,120));
			ReviewPawn->SetActorRotation(FRotator(0,Yaw,0));
			SetControlRotation(FRotator(0,Yaw,0));
		}
	};
	if (RouteReviewStage == 0 && Elapsed > (bCapture ? 2.0 : 0.75))
	{
		Check(bMenuVisible && UGameplayStatics::IsGamePaused(this), TEXT("Title menu pauses world"));
		Check(ReviewPawn != nullptr, TEXT("Player spawned"));
		if (!ReviewPawn) { FPlatformMisc::RequestExit(false); return; }
		RouteReviewStartLocation = ReviewPawn->GetActorLocation();
		CloseMenu();
		Advance();
	}
	else if (RouteReviewStage == 1)
	{
		if (ReviewPawn) { ReviewPawn->AddMovementInput(FVector::ForwardVector, 1.0f); }
		if (Elapsed > (bCapture ? 2.5 : 1.5))
		{
			Check(!UGameplayStatics::IsGamePaused(this), TEXT("Entering game resumes world"));
			Check(ReviewPawn && FVector::Dist2D(ReviewPawn->GetActorLocation(), RouteReviewStartLocation) > 100.0f, TEXT("Walking moves player"));
			OpenPauseMenu();
			Advance();
		}
	}
	else if (RouteReviewStage == 2 && Elapsed > 0.5)
	{
		Check(bMenuVisible && UGameplayStatics::IsGamePaused(this), TEXT("Pause menu pauses world"));
		CloseMenu();
		ToggleInventory();
		Advance();
	}
	else if (RouteReviewStage == 3 && Elapsed >
		(FParse::Param(FCommandLine::Get(), TEXT("AshboundArtReview")) ? 2.0 : 0.5))
	{
		if (IsOpenWorldMap() && !bReviewMapShown)
		{
			Check(bInventoryVisible && UGameplayStatics::IsGamePaused(this), TEXT("Inventory pauses world"));
			CloseInventory();
			ToggleWorldMap();
			Check(bWorldMapVisible && UGameplayStatics::IsGamePaused(this), TEXT("World map opens and pauses"));
			bReviewMapShown = true;
			RouteReviewStageStart = Now;
			RouteReviewCaptureStage = -1;
			return;
		}
		if (bReviewMapShown)
		{
			SetWorldMapWaypoint(FVector2D(-55000,50000), FText::FromString(TEXT("Hollow Grove")));
			Check(WorldMapPin.IsValid(), TEXT("Map waypoint reaches terrain"));
			CloseWorldMap();
		}
		else
		{
			Check(bInventoryVisible && UGameplayStatics::IsGamePaused(this), TEXT("Inventory pauses world"));
			CloseInventory();
		}
		Check(!UGameplayStatics::IsGamePaused(this), TEXT("Closing inventory resumes world"));
		const bool bTrial = IsPilgrimTrialMap();
		int32 MeshActors = 0;
		int32 EmptyMeshActors = 0;
		for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
		{
			++MeshActors;
			if (!It->GetStaticMeshComponent() || !It->GetStaticMeshComponent()->GetStaticMesh()) { ++EmptyMeshActors; }
			else
			{
				const FBox Bounds = It->GetStaticMeshComponent()->Bounds.GetBox();
				if (Bounds.GetExtent().X > 900 && Bounds.GetExtent().Y > 800 && FMath::Abs(Bounds.Max.Z) < 100)
				{
					UE_LOG(LogAshbound, Display, TEXT("[RouteReview] Floor mesh %s %s bounds %s to %s"), *It->GetName(),
						*It->GetStaticMeshComponent()->GetStaticMesh()->GetName(), *Bounds.Min.ToString(), *Bounds.Max.ToString());
				}
			}
		}
		UE_LOG(LogAshbound, Display, TEXT("[RouteReview] Static mesh actors %d, empty %d"), MeshActors, EmptyMeshActors);
		const TArray<FVector> Points = IsOpenWorldMap()
			? TArray<FVector>{ FVector(-65000, -60000, 0), FVector(0, 0, 200), FVector(-55000, 50000, 450), FVector(55000, -45000, -200), FVector(55000, 55000, 750), FVector(-32000, -30000, 0) }
			: bTrial
			? TArray<FVector>{ FVector(-1440, 0, 0), FVector(0, 0, 0), FVector(900, 0, 0), FVector(1330, 0, 0) }
			: TArray<FVector>{ FVector(-1550, 0, 0), FVector(-680, 0, 0), FVector(1050, 0, 0), FVector(2000, 0, 0) };
		for (const FVector& Point : Points)
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(RouteReview), false, ReviewPawn);
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0, 0, 2500), Point - FVector(0, 0, 2500), ECC_Pawn, Params);
			Check(bHit && Hit.ImpactNormal.Z > 0.5f && (IsOpenWorldMap() || Hit.ImpactPoint.Z > -100.0f), *FString::Printf(TEXT("Floor at %s"), *Point.ToString()));
		}
		if (AAshboundCharacter* ReviewCharacter = Cast<AAshboundCharacter>(ReviewPawn))
		{
			ReviewCharacter->SetActorLocation(FVector(0, 0, -10000));
			ReviewCharacter->FellOutOfWorld(*GetDefault<UDamageType>());
			Check(ReviewCharacter->GetActorLocation().Z > -100.0f, TEXT("Fall recovery returns to ground"));
		}
		if (IsOpenWorldMap())
		{
			UE_LOG(LogAshbound, Display, TEXT("[RouteReview] Nav system=%s config=%s"),
				*GetNameSafe(FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld())),
				*GetNameSafe(GetWorld()->GetWorldSettings()->GetNavigationSystemConfig()));
			for (TActorIterator<ANavMeshBoundsVolume> It(GetWorld()); It; ++It)
			{ UE_LOG(LogAshbound, Display, TEXT("[RouteReview] Nav volume actor=%s component=%s bounds=%s"), *It->GetActorLocation().ToString(),
				*It->GetBrushComponent()->GetComponentLocation().ToString(), *It->GetComponentsBoundingBox(true).ToString()); }
			TArray<AAshboundWorldEncounter*> Encounters;
			for (TActorIterator<AAshboundWorldEncounter> It(GetWorld()); It; ++It) { Encounters.Add(*It); }
			Check(Encounters.Num() == 3, TEXT("Three world encounters placed"));
			if (Encounters.Num() == 3 && ReviewPawn)
			{
				FocusReviewGuardian(Encounters[0]->LinkedGuardian);
				ReviewPawn->SetActorLocation(Encounters[0]->GetActorLocation() + FVector(1400, 0, 0));
				SetControlRotation(FRotator(0, 180, 0));
				Advance();
				return;
			}
		}
		UE_LOG(LogAshbound, Display, TEXT("[RouteReview] %s complete: %s"), *GetWorld()->GetMapName(), bRouteReviewPassed ? TEXT("PASS") : TEXT("FAIL"));
		bRouteReview = false;
		FPlatformMisc::RequestExit(false);
	}
	else if (IsOpenWorldMap() && RouteReviewStage >= 4 && RouteReviewStage <= 6 && Elapsed > 1.5)
	{
		TArray<AAshboundWorldEncounter*> Encounters;
		for (TActorIterator<AAshboundWorldEncounter> It(GetWorld()); It; ++It) { Encounters.Add(*It); }
		const int32 Index = RouteReviewStage - 4;
		AAshboundWorldEncounter* Encounter = Encounters.IsValidIndex(Index) ? Encounters[Index] : nullptr;
		Check(Encounter && Encounter->LinkedGuardian && Encounter->LinkedGuardian->GetCombatAIComponent() &&
			Encounter->LinkedGuardian->GetCombatAIComponent()->HasEncounterStarted(), TEXT("Guardian activates in its court"));
		if (Encounter)
		{
			FNavLocation NavPoint;
			UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
			Check(Nav && Nav->ProjectPointToNavigation(Encounter->GetActorLocation(), NavPoint, FVector(300, 300, 500)), TEXT("Court has navigation"));
			if (Encounter->LinkedGuardian && Encounter->LinkedGuardian->GetPostureComponent())
			{
				const UAshboundGuardianVisual* Art = Encounter->LinkedGuardian->FindComponentByClass<UAshboundGuardianVisual>();
				Check(Art && Art->IsReady(), TEXT("Original guardian model and motion clips loaded"));
				UPostureComponent* Vitals = Encounter->LinkedGuardian->GetPostureComponent();
				AAshboundCharacter* ReviewCharacter = Cast<AAshboundCharacter>(ReviewPawn);
				const int32 Before = ReviewCharacter ? ReviewCharacter->GetAshRunes() : 0;
				for (int32 N = 0; N < 10 && Vitals->IsAlive(); ++N) { Vitals->ConsumeDeathblowNode(); }
				Check(!Vitals->IsAlive() && HasDefeatedWorldGuardian(Encounter->GuardianId), TEXT("Guardian defeat records progress"));
				Check(ReviewCharacter && ReviewCharacter->GetAshRunes() >= Before + Encounter->BonusAsh, TEXT("Guardian reward granted"));
				const EAshboundRelic Relic = Encounter->GuardianId == TEXT("GroveGuardian") ? EAshboundRelic::RootSeed :
					Encounter->GuardianId == TEXT("FoundryGuardian") ? EAshboundRelic::EmberSeal : EAshboundRelic::HollowLens;
				Check((WorldRelicMask & AshboundRelicBit(Relic)) != 0, TEXT("Guardian relic unlocked"));
				if (ReviewCharacter && ReviewCharacter->GetPostureComponent())
				{
					EquipWorldRelic(EAshboundRelic::None);
					UPostureComponent* PlayerVitals = ReviewCharacter->GetPostureComponent();
					const float HP = PlayerVitals->MaxHealth, Stamina = PlayerVitals->MaxStamina, Regen = PlayerVitals->StaminaRegenPerSec;
					Check(EquipWorldRelic(Relic), TEXT("Unlocked relic equips"));
					Check(FMath::IsNearlyEqual(PlayerVitals->MaxHealth, HP + (Relic == EAshboundRelic::RootSeed ? 20.f : 0.f)) &&
						FMath::IsNearlyEqual(PlayerVitals->MaxStamina, Stamina + (Relic == EAshboundRelic::EmberSeal ? 18.f : 0.f)) &&
						FMath::IsNearlyEqual(PlayerVitals->StaminaRegenPerSec, Regen * (Relic == EAshboundRelic::HollowLens ? 1.15f : 1.f)),
						TEXT("Relic bonus applied once"));
				}
				Encounter->LinkedGuardian->ResetCombatActor_Implementation();
				Check(!Vitals->IsAlive(), TEXT("Defeated guardian stays defeated after rest reset"));
			}
		}
		if (Encounters.IsValidIndex(Index + 1) && ReviewPawn)
		{
			FocusReviewGuardian(Encounters[Index + 1]->LinkedGuardian);
			ReviewPawn->SetActorLocation(Encounters[Index + 1]->GetActorLocation() + FVector(1400, 0, 0));
			SetControlRotation(FRotator(0, 180, 0));
			Advance();
		}
		else
		{
			UAshboundSaveGame* Snapshot = Cast<UAshboundSaveGame>(UGameplayStatics::CreateSaveGameObject(UAshboundSaveGame::StaticClass()));
			TArray<uint8> Bytes;
			if (Snapshot)
			{
				Snapshot->DefeatedWorldGuardians = DefeatedWorldGuardians;
				Snapshot->WorldRelicMask = WorldRelicMask;
				Snapshot->EquippedWorldRelic = EquippedWorldRelic;
			}
			const bool bSerialized = Snapshot && UGameplayStatics::SaveGameToMemory(Snapshot, Bytes);
			UAshboundSaveGame* Restored = bSerialized ? Cast<UAshboundSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes)) : nullptr;
			Check(Restored && Restored->DefeatedWorldGuardians.Num() == 3, TEXT("Guardian progress survives save serialization"));
			Check(Restored && Restored->WorldRelicMask == 7 && Restored->EquippedWorldRelic == EquippedWorldRelic,
				TEXT("Relic unlocks and selection survive save serialization"));
			if (FParse::Param(FCommandLine::Get(), TEXT("AshboundExplorationReview")))
			{
				VisitSite(FVector2D(28500,-26500), 0.f);
				Advance();
				return;
			}
			UE_LOG(LogAshbound, Display, TEXT("[RouteReview] %s complete: %s"), *GetWorld()->GetMapName(), bRouteReviewPassed ? TEXT("PASS") : TEXT("FAIL"));
			bRouteReview = false;
			FPlatformMisc::RequestExit(false);
		}
	}
	else if (IsOpenWorldMap() && RouteReviewStage == 7 && Elapsed > 2.5)
	{
		VisitSite(FVector2D(-37500,-30000), 0.f);
		Advance();
	}
	else if (IsOpenWorldMap() && RouteReviewStage == 8 && Elapsed > 2.5)
	{
		if (AAshboundCharacter* ReviewCharacter = Cast<AAshboundCharacter>(ReviewPawn))
		{
			RouteReviewStartLocation = ReviewCharacter->GetActorLocation();
			ReviewCharacter->SetActorLocation(RouteReviewStartLocation - FVector(0,0,600));
			ReviewCharacter->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
			Advance();
		}
		else
		{
			Check(false, TEXT("Exploration review player exists"));
			bRouteReview = false;
			FPlatformMisc::RequestExit(false);
		}
	}
	else if (IsOpenWorldMap() && RouteReviewStage == 9 && Elapsed > 1.5)
	{
		Check(ReviewPawn && FVector::Dist(ReviewPawn->GetActorLocation(), RouteReviewStartLocation) < 300.f,
			TEXT("Underground recovery returns to last safe ground"));
		UE_LOG(LogAshbound, Display, TEXT("[RouteReview] %s complete: %s"), *GetWorld()->GetMapName(), bRouteReviewPassed ? TEXT("PASS") : TEXT("FAIL"));
		bRouteReview = false;
		FPlatformMisc::RequestExit(false);
	}
}
#endif

void AAshboundPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(CrowAmbTimerHandle);
		GetWorld()->GetTimerManager().ClearTimer(Act2RevealTimerHandle);
		GetWorld()->GetTimerManager().ClearTimer(CourtyardWatchTimerHandle);
		GetWorld()->GetTimerManager().ClearTimer(WorldNoticeTimer);
	}
	CancelPendingFastTravel();
	PendingBossAfterAct3.Reset();
	PendingGuardianAfterIntro.Reset();
	PendingGuardianIntroId = NAME_None;
	if (IsValid(CinematicDirector))
	{
		CinematicDirector->OnCutsceneFinished.RemoveAll(this);
		CinematicDirector->Destroy();
		CinematicDirector = nullptr;
	}
	if (AmbWindComp) { AmbWindComp->Stop(); AmbWindComp->DestroyComponent(); AmbWindComp = nullptr; }
	if (BossMusicBaseComp) { BossMusicBaseComp->Stop(); BossMusicBaseComp->DestroyComponent(); BossMusicBaseComp = nullptr; }
	if (BossMusicPercComp) { BossMusicPercComp->Stop(); BossMusicPercComp->DestroyComponent(); BossMusicPercComp = nullptr; }
	if (ActiveMenuWidget) { ActiveMenuWidget->RemoveFromParent(); }
	if (ActiveInventoryWidget) { ActiveInventoryWidget->RemoveFromParent(); }
	if (ActiveWorldMap) { ActiveWorldMap->RemoveFromParent(); ActiveWorldMap = nullptr; }
	if (WorldMapPin.IsValid()) { WorldMapPin->Destroy(); }
	SetPause(false);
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
			FInputKeyBinding& MapBind = InputComponent->BindKey(EKeys::M, IE_Pressed, this, &AAshboundPlayerController::ToggleWorldMap);
			MapBind.bExecuteWhenPaused = true;
			InputComponent->BindKey(EKeys::H, IE_Pressed, this, &AAshboundPlayerController::HandleToggleMountKey);
			InputComponent->BindKey(EKeys::V, IE_Pressed, this, &AAshboundPlayerController::HandleHorseRearKey);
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
		SubtitleScale = FMath::Clamp(Save->SubtitleScale, 0.8f, 1.5f);
		bReducedCameraShake = Save->bReducedCameraShake;
		bBossDefeatedSaved = Save->bBossDefeated;
		DefeatedWorldGuardians = Save->DefeatedWorldGuardians;
		WorldRelicMask = Save->WorldRelicMask & 7;
		for (FName Id : DefeatedWorldGuardians) { UnlockWorldRelic(Id); }
		EquippedWorldRelic = (WorldRelicMask & AshboundRelicBit(Save->EquippedWorldRelic))
			? Save->EquippedWorldRelic : EAshboundRelic::None;
		bStoryStartedSaved = Save->bStoryStarted;
		JourneyGuideStep = FMath::Min<uint8>(Save->JourneyGuideStep, 10);
		ClaimedExplorationRewardsSaved = Save->ClaimedExplorationRewards;
		DiscoveredGracesSaved = Save->DiscoveredGraces;
		PlayedGuardianIntrosSaved = Save->PlayedGuardianIntros;
		RungBellsSaved = Save->RungBells;
		LitBraziersSaved = Save->LitBraziers;
		BonusMaxGourdsSaved = FMath::Max(0, Save->BonusMaxGourds);
		BonusMaxEmblemsSaved = FMath::Max(0, Save->BonusMaxEmblems);
		bExplorationMemoryClaimedSaved = Save->bExplorationMemoryClaimed;
		if (bExplorationMemoryClaimedSaved)
		{
			ClaimedExplorationRewardsSaved.Add(TEXT("DefaultEmberMemory"));
		}
		else if (ClaimedExplorationRewardsSaved.Contains(TEXT("DefaultEmberMemory")))
		{
			bExplorationMemoryClaimedSaved = true;
		}
		bHasSavedCheckpoint = Save->bHasCheckpoint;
		LoadedCheckpointTransform = Save->CheckpointTransform;
		LoadedCheckpointMapName = Save->CheckpointMapName;
		bCheckpointRestorePending = bHasSavedCheckpoint;
		const uint8 RawWeapon = static_cast<uint8>(Save->EquippedWeapon);
		const uint8 RawArmor = static_cast<uint8>(Save->EquippedArmor);
		LoadedWeapon = (RawWeapon <= static_cast<uint8>(EPlayerWeaponType::BattleAxe)) ? Save->EquippedWeapon : EPlayerWeaponType::Sword;
		LoadedArmor = (RawArmor <= static_cast<uint8>(EPlayerArmorType::WhiteTiger)) ? Save->EquippedArmor : EPlayerArmorType::KnightPlate;
		LoadedAshRunes = FMath::Max(0, Save->AshRunes);
		LoadedVigorLevel = FMath::Clamp(Save->VigorLevel, 1, 99);
		LoadedEnduranceLevel = FMath::Clamp(Save->EnduranceLevel, 1, 99);
		LoadedStrengthLevel = FMath::Clamp(Save->StrengthLevel, 1, 99);
		bSaveLoaded = true;
		bSuppressSave = true;
		if (AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()))
		{
			PlayerChar->SetWorldRelic(EquippedWorldRelic);
			PlayerChar->ApplyStatLevels(LoadedVigorLevel, LoadedEnduranceLevel, LoadedStrengthLevel, LoadedAshRunes);
			PlayerChar->EquipArmor(LoadedArmor, /*bPlayAudio=*/false);
			PlayerChar->EquipWeapon(LoadedWeapon, /*bPlayAudio=*/false);
			ApplyBonusConsumableCaps(PlayerChar, /*bRefill=*/true);
			RestorePendingCheckpoint(PlayerChar);
		}
		ApplyAudioSettings(MasterVolume, SFXVolume, AmbienceVolume, MusicVolume);
		ApplyGraphicsPreset(GraphicsPreset);
		bSuppressSave = false;
	}
}

void AAshboundPlayerController::SavePlayerProgress()
{
	if (bSuppressSave)
	{
		return;
	}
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
		const uint8 RawWeapon = static_cast<uint8>(Save->EquippedWeapon);
		const uint8 RawArmor = static_cast<uint8>(Save->EquippedArmor);
		LoadedWeapon = (RawWeapon <= static_cast<uint8>(EPlayerWeaponType::BattleAxe)) ? Save->EquippedWeapon : EPlayerWeaponType::Sword;
		LoadedArmor = (RawArmor <= static_cast<uint8>(EPlayerArmorType::WhiteTiger)) ? Save->EquippedArmor : EPlayerArmorType::KnightPlate;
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
	const uint8 RawWeapon = static_cast<uint8>(Save->EquippedWeapon);
	const uint8 RawArmor = static_cast<uint8>(Save->EquippedArmor);
	Save->EquippedWeapon = (RawWeapon <= static_cast<uint8>(EPlayerWeaponType::BattleAxe)) ? Save->EquippedWeapon : EPlayerWeaponType::Sword;
	Save->EquippedArmor = (RawArmor <= static_cast<uint8>(EPlayerArmorType::WhiteTiger)) ? Save->EquippedArmor : EPlayerArmorType::KnightPlate;
	LoadedWeapon = Save->EquippedWeapon;
	LoadedArmor = Save->EquippedArmor;
	Save->bBossDefeated = bBossDefeatedSaved;
	Save->DefeatedWorldGuardians = DefeatedWorldGuardians;
	Save->WorldRelicMask = WorldRelicMask;
	Save->EquippedWorldRelic = EquippedWorldRelic;
	Save->bStoryStarted = bStoryStartedSaved;
	Save->JourneyGuideStep = JourneyGuideStep;
	Save->bExplorationMemoryClaimed = bExplorationMemoryClaimedSaved || ClaimedExplorationRewardsSaved.Contains(TEXT("DefaultEmberMemory"));
	Save->ClaimedExplorationRewards = ClaimedExplorationRewardsSaved;
	Save->DiscoveredGraces = DiscoveredGracesSaved;
	Save->PlayedGuardianIntros = PlayedGuardianIntrosSaved;
	Save->RungBells = RungBellsSaved;
	Save->LitBraziers = LitBraziersSaved;
	Save->BonusMaxGourds = BonusMaxGourdsSaved;
	Save->BonusMaxEmblems = BonusMaxEmblemsSaved;
	Save->bHasCheckpoint = bHasSavedCheckpoint;
	Save->CheckpointTransform = LoadedCheckpointTransform;
	Save->CheckpointMapName = LoadedCheckpointMapName;
	Save->MasterVolume = MasterVolume;
	Save->SFXVolume = SFXVolume;
	Save->AmbienceVolume = AmbienceVolume;
	Save->MusicVolume = MusicVolume;
	Save->GraphicsPreset = GraphicsPreset;
	Save->SubtitleScale = SubtitleScale;
	Save->bReducedCameraShake = bReducedCameraShake;
	if (!UGameplayStatics::SaveGameToSlot(Save, UAshboundSaveGame::DefaultSlotName, UAshboundSaveGame::DefaultUserIndex))
	{
		UE_LOG(LogAshbound, Warning, TEXT("[Ashbound] SaveGameToSlot failed for slot '%s'"), UAshboundSaveGame::DefaultSlotName);
	}
}

void AAshboundPlayerController::RegisterRestedCheckpoint(const FTransform& CheckpointTransform)
{
	if (!CheckpointTransform.IsValid())
	{
		return;
	}
	bHasSavedCheckpoint = true;
	LoadedCheckpointTransform = CheckpointTransform;
	LoadedCheckpointMapName = GetWorld() ? FName(UWorld::RemovePIEPrefix(GetWorld()->GetMapName())) : NAME_None;
	SavePlayerProgress();
}

void AAshboundPlayerController::MarkBossDefeatedAndSave()
{
	bBossDefeatedSaved = true;
	if (ActiveMenuWidget)
	{
		ActiveMenuWidget->SetBossDefeatedFlag(true);
	}
	SavePlayerProgress();
}

void AAshboundPlayerController::MarkWorldGuardianDefeated(FName Id)
{
	if (!Id.IsNone() && !DefeatedWorldGuardians.Contains(Id))
	{
		DefeatedWorldGuardians.Add(Id);
		SavePlayerProgress();
	}
}

void AAshboundPlayerController::UnlockWorldRelic(FName GuardianId)
{
	if (GuardianId == TEXT("GroveGuardian")) { WorldRelicMask |= AshboundRelicBit(EAshboundRelic::RootSeed); }
	else if (GuardianId == TEXT("FoundryGuardian")) { WorldRelicMask |= AshboundRelicBit(EAshboundRelic::EmberSeal); }
	else if (GuardianId == TEXT("CitadelGuardian")) { WorldRelicMask |= AshboundRelicBit(EAshboundRelic::HollowLens); }
}

bool AAshboundPlayerController::EquipWorldRelic(EAshboundRelic Relic)
{
	if (Relic != EAshboundRelic::None && !(WorldRelicMask & AshboundRelicBit(Relic))) { return false; }
	AAshboundCharacter* PlayerCharacter = Cast<AAshboundCharacter>(GetPawn());
	if (!PlayerCharacter) { return false; }
	EquippedWorldRelic = Relic;
	PlayerCharacter->SetWorldRelic(Relic);
	SavePlayerProgress();
	return true;
}

void AAshboundPlayerController::ShowWorldNotice(const FText& Heading, const FText& Body)
{
	if (!ActiveHUDWidget || !GetWorld() || bMenuVisible || bInventoryVisible) { return; }
	ActiveHUDWidget->SetWorldNotice(Heading, Body, true);
	GetWorld()->GetTimerManager().SetTimer(WorldNoticeTimer, this, &AAshboundPlayerController::ClearWorldNotice, 6.0f, false);
}

void AAshboundPlayerController::ClearWorldNotice()
{
	if (ActiveHUDWidget) { ActiveHUDWidget->SetWorldNotice(FText::GetEmpty(), FText::GetEmpty(), false); }
}

void AAshboundPlayerController::RematchBoss()
{
	bBossDefeatedSaved = false;
	bStoryStartedSaved = false;
	if (ActiveMenuWidget)
	{
		ActiveMenuWidget->SetBossDefeatedFlag(false);
	}
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		if (ABossArenaGate* Gate = Reg->GetArenaGate())
		{
			IResettableCombatActor::Execute_ResetCombatActor(Gate);
			if (AAshboundBossCharacter* Boss = Gate->LinkedBoss.Get())
			{
				IResettableCombatActor::Execute_ResetCombatActor(Boss);
			}
		}
	}
	bAct2Scheduled = false;
	bAct1PendingAfterTitle = !IsPilgrimTrialMap() && !IsOpenWorldMap();
	if (CinematicDirector)
	{
		CinematicDirector->ResetStoryFlags();
	}
	StopBossMusic();
	SavePlayerProgress();
	CloseMenu();
}

void AAshboundPlayerController::StartNewGame()
{
	bBossDefeatedSaved = false;
	bStoryStartedSaved = false;
	DefeatedWorldGuardians.Reset();
	WorldRelicMask = 0;
	EquippedWorldRelic = EAshboundRelic::None;
	bHasSavedCheckpoint = false;
	JourneyGuideStep = 0;
	bExplorationMemoryClaimedSaved = false;
	ClaimedExplorationRewardsSaved.Reset();
	DiscoveredGracesSaved.Reset();
	PlayedGuardianIntrosSaved.Reset();
	RungBellsSaved.Reset();
	LitBraziersSaved.Reset();
	PendingBossAfterAct3.Reset();
	PendingGuardianAfterIntro.Reset();
	PendingGuardianIntroId = NAME_None;
	BonusMaxGourdsSaved = 0;
	BonusMaxEmblemsSaved = 0;
	bCheckpointRestorePending = false;
	LoadedCheckpointTransform = FTransform::Identity;
	LoadedCheckpointMapName = NAME_None;
	LoadedWeapon = EPlayerWeaponType::Sword;
	LoadedArmor = EPlayerArmorType::KnightPlate;
	LoadedAshRunes = 0;
	LoadedVigorLevel = 1;
	LoadedEnduranceLevel = 1;
	LoadedStrengthLevel = 1;
	bSaveLoaded = true;
	if (AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()))
	{
		PlayerChar->SetWorldRelic(EAshboundRelic::None);
		PlayerChar->ApplyStatLevels(1, 1, 1, 0);
		PlayerChar->EquipArmor(EPlayerArmorType::KnightPlate, false);
		PlayerChar->EquipWeapon(EPlayerWeaponType::Sword, false);
		ApplyBonusConsumableCaps(PlayerChar, /*bRefill=*/true);
		if (!IsOpenWorldMap())
		{
			if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
			{
				TArray<ASculptorsIdol*> Idols;
				Reg->GetRegisteredIdols(Idols);
				if (Idols.Num() > 0 && IsValid(Idols[0])) { Idols[0]->RestAtIdol(PlayerChar); }
			}
		}
	}
	if (ActiveMenuWidget)
	{
		ActiveMenuWidget->SetBossDefeatedFlag(false);
	}
	bAct2Scheduled = false;
	bAct1PendingAfterTitle = !IsPilgrimTrialMap() && !IsOpenWorldMap();
	if (CinematicDirector)
	{
		CinematicDirector->ResetStoryFlags();
	}
	StopBossMusic();
	SavePlayerProgress();
	if (IsOpenWorldMap())
	{
		CancelPendingFastTravel();
		UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Ashbound/Maps/L_AshboundWorld")));
		return;
	}
	CloseMenu();
}

void AAshboundPlayerController::OpenPilgrimTrial()
{
	CancelPendingFastTravel();
	SavePlayerProgress();
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Ashbound/Maps/L_AshenPilgrimTrial")));
}

void AAshboundPlayerController::OpenAshboundArena()
{
	CancelPendingFastTravel();
	SavePlayerProgress();
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Ashbound/Maps/L_AshboundArena")));
}

bool AAshboundPlayerController::IsPilgrimTrialMap() const
{
	return GetWorld() && UWorld::RemovePIEPrefix(GetWorld()->GetMapName()).Contains(TEXT("L_AshenPilgrimTrial"));
}

bool AAshboundPlayerController::IsOpenWorldMap() const
{
	return GetWorld() && UWorld::RemovePIEPrefix(GetWorld()->GetMapName()).Contains(TEXT("L_AshboundWorld"));
}

void AAshboundPlayerController::StartJourneyGuide()
{
	if (IsOpenWorldMap() || JourneyGuideStep >= 10 || bMenuVisible || bInventoryVisible || IsCutscenePlaying())
	{
		if (ActiveHUDWidget) { ActiveHUDWidget->SetJourneyGuide(FText::GetEmpty(), FText::GetEmpty(), false); }
		return;
	}
	UpdateJourneyGuidePrompt();
}

void AAshboundPlayerController::UpdateJourneyGuidePrompt()
{
	if (!ActiveHUDWidget || bMenuVisible || bInventoryVisible || IsCutscenePlaying() || JourneyGuideStep >= 10)
	{
		return;
	}
	static const TCHAR* Headings[] = {
		TEXT("THE ASHEN WAY  ·  MOVE"),
		TEXT("FIRST DUEL  ·  LOCK ON"),
		TEXT("FIRST DUEL  ·  ATTACK"),
		TEXT("FIRST DUEL  ·  DODGE"),
		TEXT("RECOVER  ·  HEAL"),
		TEXT("PERILOUS TELLS  ·  READ THE RED GLINT"),
		TEXT("DEATHBLOW  ·  PUNISH A BROKEN FOE"),
		TEXT("SCULPTOR'S IDOL  ·  REST AND PREPARE"),
		TEXT("GROW STRONGER  ·  SPEND ASH"),
		TEXT("SIDE PATH  ·  FIND THE HIDDEN EMBER")
	};
	static const TCHAR* Bodies[] = {
		TEXT("Move with WASD or the left stick. Follow the warm lanterns from the shrine approach toward the first courtyard guard."),
		TEXT("Press Q or the middle mouse button to keep the nearest foe in view. Watch the target's shoulders and weapon before committing."),
		TEXT("LMB strikes quickly. Hold RMB to charge a heavy blow; it spends more stamina. Leave enough stamina to roll clear."),
		TEXT("Roll clear of ordinary swings. Do not block perilous attacks: evade a sweep, and jump then attack to counter it."),
		TEXT("Use your Heal input when you have taken damage and the enemy is recovering. The flask has limited charges until you rest."),
		TEXT("The red perilous cue means the attack cannot be guarded. For a thrust, dodge through the line; for a sweep, jump and attack."),
		TEXT("When an enemy's posture breaks, close the gap and press Attack to perform a deathblow before the opening closes."),
		TEXT("Rest at the Sculptor's Idol to recover, save your route, and restore healing. Follow the lanterns back toward the shrine."),
		TEXT("At the Idol, spend Ash on Vigor, Endurance, or Strength. Endurance also raises stamina and its recovery rate."),
		TEXT("An optional ember memory lies off the main lane. Follow the stepping stones beside the lanterns to find the one-time cache.")
	};
	const int32 Step = FMath::Clamp(static_cast<int32>(JourneyGuideStep), 0, 9);
	const FText Heading = FText::FromString(FString::Printf(TEXT("ASHBOUND JOURNEY  ·  %02d / 10  ·  %s"), Step + 1, Headings[Step]));
	ActiveHUDWidget->SetJourneyGuide(Heading, FText::FromString(Bodies[Step]), true);
}

void AAshboundPlayerController::NotifyJourneyAction(EAshboundJourneyAction Action)
{
	if (IsOpenWorldMap() || JourneyGuideStep >= 10 || bMenuVisible || bInventoryVisible || IsCutscenePlaying())
	{
		return;
	}
	static const EAshboundJourneyAction Expected[] = {
		EAshboundJourneyAction::Move,
		EAshboundJourneyAction::LockOn,
		EAshboundJourneyAction::Attack,
		EAshboundJourneyAction::Dodge,
		EAshboundJourneyAction::Heal,
		EAshboundJourneyAction::PerilousRead,
		EAshboundJourneyAction::Deathblow,
		EAshboundJourneyAction::Grace,
		EAshboundJourneyAction::LevelUp,
		EAshboundJourneyAction::ExplorationReward
	};
	if (Expected[JourneyGuideStep] != Action)
	{
		return;
	}
	++JourneyGuideStep;
	if (JourneyGuideStep == 9 && bExplorationMemoryClaimedSaved)
	{
		JourneyGuideStep = 10;
	}
	SavePlayerProgress();
	if (JourneyGuideStep >= 10)
	{
		if (ActiveHUDWidget) { ActiveHUDWidget->SetJourneyGuide(FText::FromString(TEXT("ASHBOUND JOURNEY COMPLETE")), FText::FromString(TEXT("You have the tools to explore the cloister and face the Reaper of Ash.")), true); }
		return;
	}
	UpdateJourneyGuidePrompt();
}

bool AAshboundPlayerController::HasClaimedExplorationReward(FName RewardId) const
{
	const FName ResolvedId = RewardId.IsNone() ? FName(TEXT("DefaultEmberMemory")) : RewardId;
	if (ClaimedExplorationRewardsSaved.Contains(ResolvedId))
	{
		return true;
	}
	return ResolvedId == TEXT("DefaultEmberMemory") && bExplorationMemoryClaimedSaved;
}

bool AAshboundPlayerController::TryClaimExplorationMemory(AAshboundCharacter* PlayerChar, FName RewardId)
{
	const FName ResolvedId = RewardId.IsNone() ? FName(TEXT("DefaultEmberMemory")) : RewardId;
	if (!PlayerChar || HasClaimedExplorationReward(ResolvedId))
	{
		return false;
	}
	ClaimedExplorationRewardsSaved.Add(ResolvedId);
	if (ResolvedId == TEXT("DefaultEmberMemory"))
	{
		bExplorationMemoryClaimedSaved = true;
	}
	PlayerChar->AddAshRunes(180);
	NotifyJourneyAction(EAshboundJourneyAction::ExplorationReward);
	SavePlayerProgress();
	ShowWorldNotice(FText::FromString(TEXT("EMBER MEMORY FOUND")), FText::FromString(TEXT("180 Ash recovered. Return to the Sculptor's Idol to spend it.")));
	return true;
}

void AAshboundPlayerController::ApplyBonusConsumableCaps(AAshboundCharacter* PlayerChar, bool bRefill)
{
	if (!PlayerChar)
	{
		return;
	}
	const int32 ClampedGourds = FMath::Max(0, BonusMaxGourdsSaved);
	const int32 ClampedEmblems = FMath::Max(0, BonusMaxEmblemsSaved);
	if (UPostureComponent* PostureComp = PlayerChar->GetPostureComponent())
	{
		PostureComp->MaxGourdCharges = 3 + ClampedGourds;
		if (bRefill)
		{
			PostureComp->RestoreAll();
		}
	}
	if (UProstheticComponent* ProstheticComp = PlayerChar->FindComponentByClass<UProstheticComponent>())
	{
		ProstheticComp->MaxSpiritEmblems = 15 + ClampedEmblems;
		if (bRefill)
		{
			ProstheticComp->RestoreEmblems();
		}
	}
}

bool AAshboundPlayerController::TryClaimLootReward(
	AAshboundCharacter* PlayerChar,
	FName RewardId,
	int32 AshReward,
	int32 BonusGourds,
	int32 BonusEmblems,
	bool bRefillConsumables,
	const FText& Title,
	const FText& Body)
{
	if (!PlayerChar || RewardId.IsNone() || HasClaimedExplorationReward(RewardId))
	{
		return false;
	}
	ClaimedExplorationRewardsSaved.Add(RewardId);
	if (RewardId == TEXT("DefaultEmberMemory"))
	{
		bExplorationMemoryClaimedSaved = true;
	}
	if (AshReward > 0)
	{
		PlayerChar->AddAshRunes(AshReward);
	}
	UPostureComponent* PostureComp = PlayerChar->GetPostureComponent();
	if (BonusGourds > 0)
	{
		BonusMaxGourdsSaved += BonusGourds;
		if (PostureComp)
		{
			PostureComp->MaxGourdCharges += BonusGourds;
		}
	}
	UProstheticComponent* ProstheticComp = PlayerChar->FindComponentByClass<UProstheticComponent>();
	if (BonusEmblems > 0)
	{
		BonusMaxEmblemsSaved += BonusEmblems;
		if (ProstheticComp)
		{
			ProstheticComp->MaxSpiritEmblems += BonusEmblems;
		}
	}
	if (bRefillConsumables)
	{
		if (PostureComp)
		{
			PostureComp->RestoreAll();
		}
		if (ProstheticComp)
		{
			ProstheticComp->RestoreEmblems();
		}
	}
	SavePlayerProgress();
	if (GetWorld())
	{
		if (const UCombatStateComponent* State = PlayerChar->GetCombatStateComponent())
		{
			if (State->FeedbackData && State->FeedbackData->LevelUpSFX)
			{
				UGameplayStatics::PlaySound2D(GetWorld(), State->FeedbackData->LevelUpSFX, 0.85f * MasterVolume * SFXVolume, 1.0f);
			}
		}
	}
	ShowWorldNotice(Title, Body);
	return true;
}

bool AAshboundPlayerController::HasDiscoveredGrace(FName GraceId) const
{
	return !GraceId.IsNone() && DiscoveredGracesSaved.Contains(GraceId);
}

bool AAshboundPlayerController::DiscoverGrace(FName GraceId, const FText& DisplayName)
{
	if (GraceId.IsNone() || DiscoveredGracesSaved.Contains(GraceId))
	{
		return false;
	}
	DiscoveredGracesSaved.Add(GraceId);
	SavePlayerProgress();
	return true;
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
		AmbWindComp->SetVolumeMultiplier(0.48f * DialogueDuckScale * MasterVolume * AmbienceVolume);
	}
	if (BossMusicBaseComp)
	{
		BossMusicBaseComp->SetVolumeMultiplier(0.34f * DialogueDuckScale * MasterVolume * MusicVolume);
	}
	if (BossMusicPercComp)
	{
		BossMusicPercComp->SetVolumeMultiplier(0.30f * DialogueDuckScale * MasterVolume * MusicVolume);
	}
	if (IsValid(CinematicDirector))
	{
		CinematicDirector->SetActiveVoiceVolume(MasterVolume);
	}
	SavePlayerProgress();
}

void AAshboundPlayerController::SetDialogueAudioDuck(bool bDuck)
{
	DialogueDuckScale = bDuck ? 0.30f : 1.0f;
	if (AmbWindComp)
	{
		AmbWindComp->AdjustVolume(0.45f, 0.48f * DialogueDuckScale * MasterVolume * AmbienceVolume);
	}
	if (BossMusicBaseComp)
	{
		BossMusicBaseComp->AdjustVolume(0.45f, 0.34f * DialogueDuckScale * MasterVolume * MusicVolume);
	}
	if (BossMusicPercComp)
	{
		BossMusicPercComp->AdjustVolume(0.45f, 0.30f * DialogueDuckScale * MasterVolume * MusicVolume);
	}
}

void AAshboundPlayerController::EnsureCinematicDirector()
{
	if (IsValid(CinematicDirector) || !GetWorld() || !IsLocalPlayerController())
	{
		return;
	}
	FActorSpawnParameters SP;
	SP.Owner = this;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	CinematicDirector = GetWorld()->SpawnActor<AAshboundCinematicDirector>(AAshboundCinematicDirector::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
	if (CinematicDirector)
	{
		CinematicDirector->OnCutsceneFinished.AddUObject(this, &AAshboundPlayerController::HandleCutsceneFinished);
		CinematicDirector->SetSubtitleScale(SubtitleScale);
	}
}

void AAshboundPlayerController::SetCinematicHUDHidden(bool bHideHUD)
{
	if (ActiveHUDWidget)
	{
		ActiveHUDWidget->SetCinematicMode(bHideHUD);
	}
}

bool AAshboundPlayerController::IsCutscenePlaying() const
{
	return IsValid(CinematicDirector) && CinematicDirector->IsCutscenePlaying();
}

bool AAshboundPlayerController::TryPlayBossIntroCutscene(AActor* LinkedBoss)
{
	EnsureCinematicDirector();
	if (!IsValid(CinematicDirector) || !LinkedBoss)
	{
		return false;
	}
	if (CinematicDirector->HasPlayedCutscene(EAshboundCutsceneId::Act3_SanctumConfrontation))
	{
		return false;
	}
	PendingBossAfterAct3 = LinkedBoss;
	if (CinematicDirector->PlayCutscene(EAshboundCutsceneId::Act3_SanctumConfrontation, false))
	{
		return true;
	}
	PendingBossAfterAct3.Reset();
	return false;
}

bool AAshboundPlayerController::HasPlayedGuardianIntro(FName GuardianId) const
{
	return !GuardianId.IsNone() && PlayedGuardianIntrosSaved.Contains(GuardianId);
}

bool AAshboundPlayerController::TryPlayGuardianIntroCutscene(AActor* LinkedBoss, FName GuardianId)
{
	if (!LinkedBoss || GuardianId.IsNone() || HasPlayedGuardianIntro(GuardianId))
	{
		return false;
	}
	EAshboundCutsceneId CutsceneId = EAshboundCutsceneId::None;
	if (GuardianId == TEXT("GroveGuardian"))
	{
		CutsceneId = EAshboundCutsceneId::Guardian_GroveIntro;
	}
	else if (GuardianId == TEXT("FoundryGuardian"))
	{
		CutsceneId = EAshboundCutsceneId::Guardian_FoundryIntro;
	}
	else if (GuardianId == TEXT("CitadelGuardian"))
	{
		CutsceneId = EAshboundCutsceneId::Guardian_CitadelIntro;
	}
	else
	{
		return false;
	}
	EnsureCinematicDirector();
	if (!IsValid(CinematicDirector))
	{
		return false;
	}
	PendingGuardianAfterIntro = LinkedBoss;
	PendingGuardianIntroId = GuardianId;
	if (CinematicDirector->PlayCutsceneForBoss(CutsceneId, LinkedBoss))
	{
		PlayedGuardianIntrosSaved.Add(GuardianId);
		SavePlayerProgress();
		return true;
	}
	PendingGuardianAfterIntro.Reset();
	PendingGuardianIntroId = NAME_None;
	return false;
}

void AAshboundPlayerController::PlayFloatingVoiceBeat(FName LineId, const FText& SpeakerName, const FText& SubtitleText, bool bIsBossAccent)
{
	EnsureCinematicDirector();
	if (IsValid(CinematicDirector))
	{
		CinematicDirector->PlayFloatingVoiceBeat(LineId, SpeakerName, SubtitleText, bIsBossAccent);
	}
}

void AAshboundPlayerController::HandleCutsceneFinished(EAshboundCutsceneId FinishedId)
{
	if (FinishedId == EAshboundCutsceneId::Act3_SanctumConfrontation)
	{
		const UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this);
		const ABossArenaGate* Gate = Reg ? Reg->GetArenaGate() : nullptr;
		if (Gate && Gate->IsEncounterActive())
		{
			if (AAshboundBossCharacter* Boss = Cast<AAshboundBossCharacter>(PendingBossAfterAct3.Get()))
			{
				const UPostureComponent* BP = Boss->GetPostureComponent();
				if (BP && BP->IsAlive())
				{
					if (AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()))
					{
						if (UCombatAIComponent* BossAI = Boss->GetCombatAIComponent())
						{
							BossAI->ActivateEncounter(PlayerChar);
						}
					}
					StartBossMusic();
				}
			}
		}
		PendingBossAfterAct3.Reset();
	}
	else if (FinishedId == EAshboundCutsceneId::Guardian_GroveIntro
		|| FinishedId == EAshboundCutsceneId::Guardian_FoundryIntro
		|| FinishedId == EAshboundCutsceneId::Guardian_CitadelIntro)
	{
		AAshboundBossCharacter* Boss = Cast<AAshboundBossCharacter>(PendingGuardianAfterIntro.Get());
		const FName GuardianId = PendingGuardianIntroId;
		PendingGuardianAfterIntro.Reset();
		PendingGuardianIntroId = NAME_None;
		if (Boss && IsValid(Boss) && !HasDefeatedWorldGuardian(GuardianId))
		{
			const UPostureComponent* BP = Boss->GetPostureComponent();
			if (BP && BP->IsAlive())
			{
				if (AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()))
				{
					if (UCombatAIComponent* BossAI = Boss->GetCombatAIComponent())
					{
						if (!BossAI->HasEncounterStarted())
						{
							BossAI->ActivateEncounter(PlayerChar);
						}
					}
				}
				StartBossMusic();
				ShowWorldNotice(Boss->BossDisplayName, FText::FromString(TEXT("Guardian encounter")));
			}
		}
	}
	else if (FinishedId == EAshboundCutsceneId::Act1_CourtyardOath)
	{
		StartJourneyGuide();
	}
}

void AAshboundPlayerController::CheckCourtyardCleared()
{
	if (IsOpenWorldMap()) { return; }
	if (bAct2Scheduled || bMenuVisible || IsCutscenePlaying() || bBossDefeatedSaved || !GetWorld())
	{
		return;
	}
	EnsureCinematicDirector();
	if (!IsValid(CinematicDirector) || CinematicDirector->HasPlayedCutscene(EAshboundCutsceneId::Act2_ToriiThreshold))
	{
		return;
	}
	UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this);
	if (!Reg) { return; }
	TArray<AAshboundEnemy*> Enemies;
	Reg->GetRegisteredEnemies(Enemies);
	int32 CourtyardFound = 0;
	int32 CourtyardAlive = 0;
	bool bBossAlive = false;
	for (AAshboundEnemy* E : Enemies)
	{
		if (!IsValid(E)) { continue; }
		const UPostureComponent* P = E->GetPostureComponent();
		if (!P) { continue; }
		if (Cast<AAshboundBossCharacter>(E))
		{
			if (P->IsAlive()) { bBossAlive = true; }
		}
		else
		{
			++CourtyardFound;
			if (P->IsAlive()) { ++CourtyardAlive; }
		}
	}
	if (const AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()); !PlayerChar || PlayerChar->GetActorLocation().X > 80.0f)
	{
		return;
	}
	if (CourtyardFound > 0 && CourtyardAlive == 0 && bBossAlive)
	{
		bAct2Scheduled = true;
		GetWorld()->GetTimerManager().SetTimer(Act2RevealTimerHandle, this, &AAshboundPlayerController::TriggerAct2Cutscene, 1.15f, false);
	}
}

void AAshboundPlayerController::TriggerAct2Cutscene()
{
	if (bMenuVisible || IsCutscenePlaying())
	{
		bAct2Scheduled = false;
		return;
	}
	if (const AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn()))
	{
		if (const UPostureComponent* P = PlayerChar->GetPostureComponent(); P && !P->IsAlive())
		{
			bAct2Scheduled = false;
			return;
		}
		// Only trigger the Torii reveal while still west of the fog gate!
		if (PlayerChar->GetActorLocation().X > 80.0f)
		{
			bAct2Scheduled = false;
			return;
		}
	}
	EnsureCinematicDirector();
	if (IsValid(CinematicDirector))
	{
		CinematicDirector->PlayCutscene(EAshboundCutsceneId::Act2_ToriiThreshold, false);
	}
}

void AAshboundPlayerController::PlayCutscene(int32 ActNum)
{
	if (bMenuVisible) { CloseMenu(); }
	EnsureCinematicDirector();
	if (!IsValid(CinematicDirector)) { return; }
	EAshboundCutsceneId Id = EAshboundCutsceneId::Act1_CourtyardOath;
	if (ActNum == 2) { Id = EAshboundCutsceneId::Act2_ToriiThreshold; }
	else if (ActNum == 3) { Id = EAshboundCutsceneId::Act3_SanctumConfrontation; }
	CinematicDirector->PlayCutscene(Id, true);
}

void AAshboundPlayerController::FreezeCutsceneShot(int32 ActNum, int32 ShotIdx, float NormT, float JawOpen)
{
	if (bMenuVisible)
	{
		bMenuVisible = false;
		bAct1PendingAfterTitle = false;
		SetPause(false);
		if (ActiveMenuWidget) { ActiveMenuWidget->SetVisibility(ESlateVisibility::Collapsed); }
		ApplyUIMode(nullptr, false);
	}
	EnsureCinematicDirector();
	if (!IsValid(CinematicDirector)) { return; }
	EAshboundCutsceneId Id = EAshboundCutsceneId::Act1_CourtyardOath;
	if (ActNum == 2) { Id = EAshboundCutsceneId::Act2_ToriiThreshold; }
	else if (ActNum == 3) { Id = EAshboundCutsceneId::Act3_SanctumConfrontation; }
	CinematicDirector->DebugFreezeShot(Id, ShotIdx, NormT, JawOpen);
}

void AAshboundPlayerController::FreezePerfShot(int32 ActNum, int32 ShotIdx, float SpeechTimeSec)
{
	if (bMenuVisible)
	{
		bMenuVisible = false;
		bAct1PendingAfterTitle = false;
		SetPause(false);
		if (ActiveMenuWidget) { ActiveMenuWidget->SetVisibility(ESlateVisibility::Collapsed); }
		ApplyUIMode(nullptr, false);
	}
	EnsureCinematicDirector();
	if (!IsValid(CinematicDirector)) { return; }
	EAshboundCutsceneId Id = EAshboundCutsceneId::Act1_CourtyardOath;
	if (ActNum == 2) { Id = EAshboundCutsceneId::Act2_ToriiThreshold; }
	else if (ActNum == 3) { Id = EAshboundCutsceneId::Act3_SanctumConfrontation; }
	CinematicDirector->DebugFreezePerformanceFrame(Id, ShotIdx, SpeechTimeSec);
}

void AAshboundPlayerController::SkipActiveCutscene()
{
	if (IsValid(CinematicDirector))
	{
		CinematicDirector->SkipCutscene();
	}
}

void AAshboundPlayerController::ApplyGraphicsPreset(int32 PresetIndex)
{
	GraphicsPreset = FMath::Clamp(PresetIndex, 0, 2);
	const int32 Q = GraphicsPreset; // 0=Low, 1=Medium, 2=High (capped safely for 6 GB VRAM)
	if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		Settings->SetShadowQuality(Q);
		Settings->SetGlobalIlluminationQuality(Q);
		Settings->SetReflectionQuality(Q);
		Settings->SetVisualEffectQuality(Q);
		Settings->SetPostProcessingQuality(Q);
		Settings->ApplyNonResolutionSettings();
		Settings->SaveSettings();
	}
	SavePlayerProgress();
}

void AAshboundPlayerController::ApplySubtitleScale(float InSubtitleScale)
{
	SubtitleScale = FMath::Clamp(InSubtitleScale, 0.8f, 1.5f);
	EnsureCinematicDirector();
	if (IsValid(CinematicDirector))
	{
		CinematicDirector->SetSubtitleScale(SubtitleScale);
	}
	SavePlayerProgress();
}

void AAshboundPlayerController::ApplyReducedCameraShake(bool bEnabled)
{
	bReducedCameraShake = bEnabled;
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
		AmbWindComp = UGameplayStatics::SpawnSound2D(GetWorld(), FB->AmbWindLoopSFX, 0.48f * DialogueDuckScale * MasterVolume * AmbienceVolume, 1.0f, 0.0f, nullptr, false, false);
		if (AmbWindComp) { AmbWindComp->bIsUISound = true; AmbWindComp->FadeIn(1.2f, 0.48f * DialogueDuckScale * MasterVolume * AmbienceVolume); }
	}
	if (FB->AmbCrowsSFX && !GetWorld()->GetTimerManager().IsTimerActive(CrowAmbTimerHandle))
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
			UGameplayStatics::PlaySound2D(GetWorld(), State->FeedbackData->AmbCrowsSFX, 0.18f * DialogueDuckScale * MasterVolume * AmbienceVolume, FMath::FRandRange(0.94f, 1.05f));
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
	if (!FB->BossMusicLoopSFX && !FB->BossMusicPercSFX && !FB->BossGateStingerSFX)
	{
		return;
	}
	if (FB->BossGateStingerSFX)
	{
		UGameplayStatics::PlaySound2D(GetWorld(), FB->BossGateStingerSFX, 0.62f * DialogueDuckScale * MasterVolume * MusicVolume, 1.0f);
	}
	if (FB->BossMusicLoopSFX)
	{
		BossMusicBaseComp = UGameplayStatics::SpawnSound2D(GetWorld(), FB->BossMusicLoopSFX, 0.34f * DialogueDuckScale * MasterVolume * MusicVolume, 1.0f, 0.0f, nullptr, false, true);
		if (BossMusicBaseComp) { BossMusicBaseComp->bIsUISound = true; BossMusicBaseComp->FadeIn(1.2f, 0.34f * DialogueDuckScale * MasterVolume * MusicVolume); }
	}
	if (FB->BossMusicPercSFX)
	{
		BossMusicPercComp = UGameplayStatics::SpawnSound2D(GetWorld(), FB->BossMusicPercSFX, 0.30f * DialogueDuckScale * MasterVolume * MusicVolume, 1.0f, 0.0f, nullptr, false, true);
		if (BossMusicPercComp) { BossMusicPercComp->bIsUISound = true; BossMusicPercComp->FadeIn(1.8f, 0.30f * DialogueDuckScale * MasterVolume * MusicVolume); }
	}
	bBossMusicActive = (BossMusicBaseComp != nullptr || BossMusicPercComp != nullptr);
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
		PlayerChar->SetInventoryOpen(bInventoryVisible || bMenuVisible || bWorldMapVisible || bFastTravelInProgress);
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
	if (bWorldMapVisible || bFastTravelInProgress) { return; }
	if (!IsLocalPlayerController() || IsCutscenePlaying())
	{
		return;
	}
	// Never bypass Title screen by pressing I.
	if (bMenuVisible && ActiveMenuWidget && ActiveMenuWidget->GetCurrentMode() == EAshboundMenuMode::Title)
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
	SetPause(true);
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
	if (!bMenuVisible) { SetPause(false); }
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
	if (bFastTravelInProgress)
	{
		return;
	}
	if (Idol && !Idol->IsDiscovered())
	{
		Idol->IgniteGrace(Cast<AAshboundCharacter>(GetPawn()));
		return;
	}
	NotifyJourneyAction(EAshboundJourneyAction::Grace);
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
	ActiveMenuWidget->SyncSettingsValues(MasterVolume, SFXVolume, AmbienceVolume, MusicVolume, GraphicsPreset, SubtitleScale, bReducedCameraShake);
	ActiveMenuWidget->SetBossDefeatedFlag(bBossDefeatedSaved);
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
	SetPause(true);
	UpdatePlayerInputBlock();
	ApplyUIMode(ActiveMenuWidget, true);
	PlayUIToggleSound(true);
}

void AAshboundPlayerController::OpenPauseMenu()
{
	if (bFastTravelInProgress)
	{
		return;
	}
	if (bInventoryVisible)
	{
		CloseInventory();
	}
	if (!ActiveMenuWidget)
	{
		return;
	}
	ActiveMenuWidget->SyncSettingsValues(MasterVolume, SFXVolume, AmbienceVolume, MusicVolume, GraphicsPreset, SubtitleScale, bReducedCameraShake);
	ActiveMenuWidget->SetBossDefeatedFlag(bBossDefeatedSaved);
	ActiveMenuWidget->SetMenuMode(EAshboundMenuMode::Pause);
	if (!ActiveMenuWidget->IsInViewport())
	{
		ActiveMenuWidget->AddToViewport(30);
	}
	ActiveMenuWidget->SetVisibility(ESlateVisibility::Visible);
	bMenuVisible = true;
	SetPause(true);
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
	const bool bWasTitle = ActiveMenuWidget && ActiveMenuWidget->GetCurrentMode() == EAshboundMenuMode::Title;
	bMenuVisible = false;
	if (ActiveMenuWidget)
	{
		ActiveMenuWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	UpdatePlayerInputBlock();
	if (!bInventoryVisible && !bWorldMapVisible)
	{
		SetPause(false);
		ApplyUIMode(nullptr, false);
	}
	PlayUIToggleSound(false);
	if (bWasTitle && bAct1PendingAfterTitle)
	{
		bAct1PendingAfterTitle = false;
		bStoryStartedSaved = true;
		SavePlayerProgress();
		EnsureCinematicDirector();
		if (IsValid(CinematicDirector))
		{
			CinematicDirector->PlayCutscene(EAshboundCutsceneId::Act1_CourtyardOath, false);
		}
	}
	else if (bWasTitle)
	{
		if (IsOpenWorldMap())
		{
			ShowWorldNotice(FText::FromString(TEXT("ASH REFUGE")), FText::FromString(TEXT("Follow the trails from the crossroads to the Grove, Foundry, and Citadel. Rest at an idol to save your route.")));
		}
		else { StartJourneyGuide(); }
	}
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
	bAct2Scheduled = false;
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
			PlayerChar->SetWorldRelic(EquippedWorldRelic);
			PlayerChar->ApplyStatLevels(LoadedVigorLevel, LoadedEnduranceLevel, LoadedStrengthLevel, LoadedAshRunes);
			PlayerChar->EquipArmor(LoadedArmor, /*bPlayAudio=*/false);
			PlayerChar->EquipWeapon(LoadedWeapon, /*bPlayAudio=*/false);
			ApplyBonusConsumableCaps(PlayerChar, /*bRefill=*/true);
			RestorePendingCheckpoint(PlayerChar);
		}
	}
	if (IsLocalPlayerController())
	{
		UpdatePlayerInputBlock();
		StartAmbientAudio();
	}
}

void AAshboundPlayerController::RestorePendingCheckpoint(AAshboundCharacter* PlayerChar)
{
	if (!bCheckpointRestorePending || !PlayerChar || !GetWorld()) { return; }
	bCheckpointRestorePending = false;
	const FName CurrentMapName(*UWorld::RemovePIEPrefix(GetWorld()->GetMapName()));
	if (LoadedCheckpointMapName.IsNone() || CurrentMapName != LoadedCheckpointMapName)
	{
		UE_LOG(LogAshbound, Warning, TEXT("[Ashbound] Checkpoint belongs to another map. Keeping player start."));
		return;
	}
	FVector SafeLocation = LoadedCheckpointTransform.GetLocation();
	const FRotator SavedRotation = LoadedCheckpointTransform.Rotator();
	FHitResult Ground;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CheckpointGround), false, PlayerChar);
	if (!GetWorld()->LineTraceSingleByChannel(Ground, SafeLocation, SafeLocation - FVector(0, 0, 180), ECC_Pawn, Params) || Ground.ImpactNormal.Z < 0.5f ||
		!GetWorld()->FindTeleportSpot(PlayerChar, SafeLocation, SavedRotation) || !PlayerChar->TeleportTo(SafeLocation, SavedRotation, false, true))
	{
		UE_LOG(LogAshbound, Warning, TEXT("[Ashbound] Checkpoint has no safe ground or is blocked. Keeping player start."));
	}
}

void AAshboundPlayerController::CancelPendingFastTravel()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FastTravelDelayTimer);
		World->GetTimerManager().ClearTimer(FastTravelFinishTimer);
	}
	if (bFastTravelInProgress)
	{
		bFastTravelInProgress = false;
	}
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
}

void AAshboundPlayerController::OnUnPossess()
{
	CancelPendingFastTravel();
	bInventoryVisible = false;
	bMenuVisible = false;
	if (ActiveInventoryWidget) { ActiveInventoryWidget->SetVisibility(ESlateVisibility::Collapsed); }
	if (ActiveMenuWidget) { ActiveMenuWidget->SetVisibility(ESlateVisibility::Collapsed); }
	SetPause(false);
	Super::OnUnPossess();
}

void AAshboundPlayerController::HandleEscapePressed()
{
	if (bWorldMapVisible) { CloseWorldMap(); return; }
	if (IsCutscenePlaying())
	{
		SkipActiveCutscene();
		return;
	}
	if (bInventoryVisible)
	{
		CloseInventory();
	}
	else if (bMenuVisible && ActiveMenuWidget)
	{
		// Keep Title screen open on Escape; return from Settings to previous menu instead of closing straight out.
		if (ActiveMenuWidget->GetCurrentMode() == EAshboundMenuMode::Title)
		{
			return;
		}
		if (ActiveMenuWidget->GetCurrentMode() == EAshboundMenuMode::Settings)
		{
			ActiveMenuWidget->ReturnFromSettings();
			return;
		}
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

void AAshboundPlayerController::ToggleWorldMap()
{
	if (bWorldMapVisible) { CloseWorldMap(); return; }
	if (!IsLocalPlayerController() || !IsOpenWorldMap() || bMenuVisible || bInventoryVisible || bFastTravelInProgress || IsCutscenePlaying()) { return; }
	ActiveWorldMap = CreateWidget<UAshboundWorldMapWidget>(this, UAshboundWorldMapWidget::StaticClass());
	if (!ActiveWorldMap) { return; }
	bWorldMapVisible = true;
	ActiveWorldMap->AddToViewport(100);
	SetPause(true);
	UpdatePlayerInputBlock();
	ApplyUIMode(ActiveWorldMap, true);
}

void AAshboundPlayerController::MarkBellRung(FName BellId)
{
	if (BellId.IsNone()) { return; }
	RungBellsSaved.Add(BellId);
	SavePlayerProgress();
}

void AAshboundPlayerController::MarkBrazierLit(FName BrazierId)
{
	if (BrazierId.IsNone()) { return; }
	LitBraziersSaved.Add(BrazierId);
	SavePlayerProgress();
}

void AAshboundPlayerController::HandleToggleMountKey()
{
	if (bMenuVisible || bInventoryVisible || bWorldMapVisible || IsCutscenePlaying()) { return; }
	if (AAshboundCharacter* PC = Cast<AAshboundCharacter>(GetPawn()))
	{
		PC->ToggleHorseMount();
	}
}

void AAshboundPlayerController::HandleHorseRearKey()
{
	if (bMenuVisible || bInventoryVisible || bWorldMapVisible || IsCutscenePlaying()) { return; }
	if (AAshboundCharacter* PC = Cast<AAshboundCharacter>(GetPawn()))
	{
		PC->TriggerHorseRear();
	}
}

void AAshboundPlayerController::CloseWorldMap()
{
	if (!bWorldMapVisible) { return; }
	bWorldMapVisible = false;
	if (ActiveWorldMap) { ActiveWorldMap->RemoveFromParent(); ActiveWorldMap = nullptr; }
	SetPause(false);
	UpdatePlayerInputBlock();
	ApplyUIMode(nullptr, false);
}

namespace
{
	static bool TraceWalkableGroundBelowRoofs(
		UWorld* World,
		const FVector2D& Sample,
		const FCollisionQueryParams& TraceParams,
		FHitResult& OutHit,
		float MinNormalZ = 0.65f,
		bool bAllowSteepFallback = false)
	{
		if (!World) { return false; }

		auto IsRoofOrCanopyHit = [](const FHitResult& Hit) -> bool
		{
			const AActor* Actor = Hit.GetActor();
			const UPrimitiveComponent* Comp = Hit.GetComponent();
			const FString ActorName = Actor ? Actor->GetName() : FString();
			const FString CompName = Comp ? Comp->GetName() : FString();
			auto HasToken = [](const FString& S) -> bool
			{
				return S.Contains(TEXT("Canopy")) || S.Contains(TEXT("Leaf")) || S.Contains(TEXT("Leaves"))
					|| S.Contains(TEXT("Foliage")) || S.Contains(TEXT("Roof")) || S.Contains(TEXT("Arch"))
					|| S.Contains(TEXT("Vault")) || S.Contains(TEXT("Ceiling")) || S.Contains(TEXT("Awning"));
			};
			return HasToken(ActorName) || HasToken(CompName);
		};
		auto IsPreferredFloorHit = [](const FHitResult& Hit) -> bool
		{
			const AActor* Actor = Hit.GetActor();
			const UPrimitiveComponent* Comp = Hit.GetComponent();
			const FString ActorName = Actor ? Actor->GetName() : FString();
			const FString CompName = Comp ? Comp->GetName() : FString();
			auto HasToken = [](const FString& S) -> bool
			{
				return S.Contains(TEXT("Landscape")) || S.Contains(TEXT("Floor")) || S.Contains(TEXT("Terrain"))
					|| S.Contains(TEXT("Ground")) || S.Contains(TEXT("Plaza")) || S.Contains(TEXT("Road"))
					|| S.Contains(TEXT("Bridge"));
			};
			return HasToken(ActorName) || HasToken(CompName);
		};

		TArray<FHitResult> AllHits;
		double CurrentTopZ = 50000.0;
		const double EndZ = -50000.0;
		for (int32 Iter = 0; Iter < 16 && CurrentTopZ > EndZ + 10.0; ++Iter)
		{
			TArray<FHitResult> Batch;
			const bool bAny = World->LineTraceMultiByChannel(
				Batch,
				FVector(Sample.X, Sample.Y, CurrentTopZ),
				FVector(Sample.X, Sample.Y, EndZ),
				ECC_WorldStatic,
				TraceParams);
			if (!bAny && Batch.IsEmpty())
			{
				break;
			}
			double LowestBlockingZ = CurrentTopZ;
			bool bFoundBlocking = false;
			bool bAllPenetrating = true;
			for (const FHitResult& H : Batch)
			{
				if (H.bBlockingHit)
				{
					bFoundBlocking = true;
					if (!H.bStartPenetrating)
					{
						bAllPenetrating = false;
						AllHits.Add(H);
						LowestBlockingZ = FMath::Min(LowestBlockingZ, static_cast<double>(H.ImpactPoint.Z));
					}
				}
			}
			if (!bFoundBlocking)
			{
				break;
			}
			CurrentTopZ = bAllPenetrating ? (CurrentTopZ - 40.0) : (LowestBlockingZ - 8.0);
		}

		if (AllHits.IsEmpty())
		{
			return false;
		}

		bool bHasWalkableNonRoof = false;
		FHitResult BestWalkableNonRoof;
		bool bHasPreferredFloor = false;
		FHitResult BestPreferredFloor;
		bool bHasAnyWalkable = false;
		FHitResult BestAnyWalkable;
		bool bHasMediumSlope = false;
		FHitResult BestMediumSlope;

		for (const FHitResult& H : AllHits)
		{
			const bool bAboveVoid = H.ImpactPoint.Z > -2000.0;
			if (H.ImpactNormal.Z > MinNormalZ && bAboveVoid)
			{
				// Prefer the lowest valid upward-facing floor below high roofs/arches/canopies.
				BestAnyWalkable = H;
				bHasAnyWalkable = true;
				if (!IsRoofOrCanopyHit(H))
				{
					BestWalkableNonRoof = H;
					bHasWalkableNonRoof = true;
					if (IsPreferredFloorHit(H))
					{
						BestPreferredFloor = H;
						bHasPreferredFloor = true;
					}
				}
			}
			else if (!bHasMediumSlope && H.ImpactNormal.Z > 0.50f && bAboveVoid)
			{
				BestMediumSlope = H;
				bHasMediumSlope = true;
			}
		}

		if (bHasPreferredFloor) { OutHit = BestPreferredFloor; return true; }
		if (bHasWalkableNonRoof) { OutHit = BestWalkableNonRoof; return true; }
		if (bHasAnyWalkable) { OutHit = BestAnyWalkable; return true; }
		if (bHasMediumSlope) { OutHit = BestMediumSlope; return true; }
		if (bAllowSteepFallback) { OutHit = AllHits[0]; return true; }
		return false;
	}
}

void AAshboundPlayerController::SetWorldMapWaypoint(FVector2D Position, const FText& Name)
{
	if (!GetWorld() || !IsOpenWorldMap()) { return; }
	Position.X = FMath::Clamp(Position.X, -200000.0, 200000.0);
	Position.Y = FMath::Clamp(Position.Y, -200000.0, 200000.0);
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(MapWaypoint), false, GetPawn());
	if (WorldMapPin.IsValid()) { TraceParams.AddIgnoredActor(WorldMapPin.Get()); }
	for (TActorIterator<AAshboundWildlife> It(GetWorld()); It; ++It) { TraceParams.AddIgnoredActor(*It); }
	for (TActorIterator<AAshboundMapPin> It(GetWorld()); It; ++It) { TraceParams.AddIgnoredActor(*It); }
	FHitResult Hit;
	const bool bFound = TraceWalkableGroundBelowRoofs(GetWorld(), Position, TraceParams, Hit, 0.65f, /*bAllowSteepFallback=*/true);
	if (!bFound) { return; }
	if (WorldMapPin.IsValid()) { WorldMapPin->Destroy(); }
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	WorldMapPin = GetWorld()->SpawnActor<AAshboundMapPin>(Hit.ImpactPoint + FVector(0,0,250), FRotator::ZeroRotator, SpawnParams);
	if (WorldMapPin.IsValid()) { WorldMapPin->PinName = Name; }
}

void AAshboundPlayerController::ClearWorldMapWaypoint()
{
	if (WorldMapPin.IsValid())
	{
		WorldMapPin->Destroy();
		WorldMapPin.Reset();
	}
}

bool AAshboundPlayerController::FastTravelToWorldLocation(FVector2D Position, const FText& DestinationName)
{
	UWorld* World = GetWorld();
	AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn());
	if (bFastTravelInProgress || !World || !IsOpenWorldMap() || !IsValid(PlayerChar))
	{
		return false;
	}

	const float CapsuleHalfHeight = PlayerChar->GetCapsuleComponent()
		? PlayerChar->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
		: 96.0f;

	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(FastTravelGround), false, PlayerChar);
	if (WorldMapPin.IsValid()) { TraceParams.AddIgnoredActor(WorldMapPin.Get()); }
	for (TActorIterator<AAshboundWildlife> It(World); It; ++It) { TraceParams.AddIgnoredActor(*It); }
	for (TActorIterator<AAshboundMapPin> It(World); It; ++It) { TraceParams.AddIgnoredActor(*It); }
	for (TActorIterator<ASculptorsIdol> It(World); It; ++It) { TraceParams.AddIgnoredActor(*It); }

	FVector SafeLocation = FVector::ZeroVector;
	bool bFoundSafeSpot = false;
	const FRotator FacingRot = PlayerChar->GetActorRotation();

	// Try exact point first, then a small ring around it so we never land inside an idol base or steep rock.
	auto TryOffset = [&](double DX, double DY) -> bool
	{
		const FVector2D Sample(
			FMath::Clamp(Position.X + DX, -200000.0, 200000.0),
			FMath::Clamp(Position.Y + DY, -200000.0, 200000.0));
		FHitResult GroundHit;
		if (!TraceWalkableGroundBelowRoofs(World, Sample, TraceParams, GroundHit, 0.65f, /*bAllowSteepFallback=*/false))
		{
			return false;
		}
		FVector Candidate = GroundHit.ImpactPoint + FVector(0.0, 0.0, CapsuleHalfHeight + 10.0);
		if (World->FindTeleportSpot(PlayerChar, Candidate, FacingRot))
		{
			SafeLocation = Candidate;
			return true;
		}
		return false;
	};

	if (TryOffset(0.0, 0.0))
	{
		bFoundSafeSpot = true;
	}
	else
	{
		constexpr double RingRadius = 240.0;
		for (int32 Step = 0; Step < 8; ++Step)
		{
			const double Angle = (UE_DOUBLE_TWO_PI * Step) / 8.0;
			if (TryOffset(FMath::Cos(Angle) * RingRadius, FMath::Sin(Angle) * RingRadius))
			{
				bFoundSafeSpot = true;
				break;
			}
		}
	}

	if (!bFoundSafeSpot)
	{
		// Final fallback: vertical multi-trace ground floor below roofs without FindTeleportSpot blocking on decorative props.
		FHitResult GroundHit;
		if (TraceWalkableGroundBelowRoofs(World, Position, TraceParams, GroundHit, 0.65f, /*bAllowSteepFallback=*/true))
		{
			SafeLocation = GroundHit.ImpactPoint + FVector(0.0, 0.0, CapsuleHalfHeight + 10.0);
			bFoundSafeSpot = true;
		}
	}

	if (!bFoundSafeSpot)
	{
		return false;
	}

	bFastTravelInProgress = true;
	CloseWorldMap();
	if (bMenuVisible) { CloseMenu(); }
	if (bInventoryVisible) { CloseInventory(); }
	SetPause(false);
	ApplyUIMode(nullptr, false);
	UpdatePlayerInputBlock();
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);

	if (const UCombatStateComponent* State = PlayerChar->GetCombatStateComponent())
	{
		if (State->FeedbackData)
		{
			USoundBase* TravelChime = State->FeedbackData->LevelUpSFX
				? State->FeedbackData->LevelUpSFX.Get()
				: State->FeedbackData->UIOpenSFX.Get();
			if (TravelChime)
			{
				UGameplayStatics::PlaySound2D(World, TravelChime, 0.56f * MasterVolume * SFXVolume, 1.06f);
			}
			USoundBase* TravelWhoosh = State->FeedbackData->RollClothSFX
				? State->FeedbackData->RollClothSFX.Get()
				: State->FeedbackData->DashStepSFX.Get();
			if (TravelWhoosh)
			{
				UGameplayStatics::PlaySound2D(World, TravelWhoosh, 0.42f * MasterVolume * SFXVolume, 0.72f);
			}
		}
	}

	// Phase 1: Elden Ring-style dark fade out (0.45s).
	if (PlayerCameraManager)
	{
		PlayerCameraManager->StartCameraFade(0.0f, 1.0f, 0.45f, FLinearColor(0.01f, 0.01f, 0.014f, 1.0f), true, true);
	}

	// Phase 2: Execute teleport under black screen at 0.50s.
	const FTimerDelegate DelayDelegate = FTimerDelegate::CreateUObject(
		this,
		&AAshboundPlayerController::ExecuteDelayedFastTravel,
		SafeLocation,
		FacingRot,
		CapsuleHalfHeight,
		DestinationName);
	World->GetTimerManager().SetTimer(FastTravelDelayTimer, DelayDelegate, 0.50f, false);
	return true;
}

void AAshboundPlayerController::ExecuteDelayedFastTravel(FVector SafeLocation, FRotator FacingRot, float CapsuleHalfHeight, FText DestinationName)
{
	UWorld* World = GetWorld();
	AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(GetPawn());
	if (!World || !IsValid(PlayerChar))
	{
		bFastTravelInProgress = false;
		SetIgnoreMoveInput(false);
		SetIgnoreLookInput(false);
		if (PlayerCameraManager)
		{
			PlayerCameraManager->StartCameraFade(1.0f, 0.0f, 0.35f, FLinearColor(0.01f, 0.01f, 0.014f, 1.0f), true, false);
		}
		UpdatePlayerInputBlock();
		return;
	}

	PlayerChar->ClearLockOn();
	USpringArmComponent* Boom = PlayerChar->GetCameraBoom();
	const bool bHadLag = Boom && Boom->bEnableCameraLag;
	if (Boom) { Boom->bEnableCameraLag = false; }

	const bool bTeleported = PlayerChar->TeleportTo(SafeLocation, FacingRot, false, true);
	if (bTeleported)
	{
		PlayerChar->ResetExplorationSafeTransform();
		if (UCharacterMovementComponent* MoveComp = PlayerChar->GetCharacterMovement())
		{
			MoveComp->StopMovementImmediately();
			MoveComp->SetMovementMode(MOVE_Walking);
		}
		SetControlRotation(FRotator(-12.0f, FacingRot.Yaw, 0.0f));
		if (PlayerCameraManager)
		{
			PlayerCameraManager->SetGameCameraCutThisFrame();
		}
		if (WorldMapPin.IsValid() && FVector::Dist2D(WorldMapPin->GetActorLocation(), SafeLocation) < 400.0)
		{
			ClearWorldMapWaypoint();
		}

		// Spawn arrival ember burst.
		UNiagaraSystem* EmbersFX = nullptr;
		if (const UCombatStateComponent* State = PlayerChar->GetCombatStateComponent(); State && State->FeedbackData)
		{
			EmbersFX = State->FeedbackData->AshEmbersVFX.Get();
		}
		if (!EmbersFX)
		{
			EmbersFX = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Ashbound/VFX/NS_AshEmbers.NS_AshEmbers"));
		}
		if (EmbersFX)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				World,
				EmbersFX,
				SafeLocation - FVector(0.0, 0.0, CapsuleHalfHeight * 0.5),
				FRotator::ZeroRotator,
				FVector(1.35f),
				true,
				true);
		}
	}
	if (Boom) { Boom->bEnableCameraLag = bHadLag; }

	// Phase 3: Settle briefly (+0.12s), then fade back in and unlock input.
	const FTimerDelegate FinishDelegate = FTimerDelegate::CreateUObject(
		this,
		&AAshboundPlayerController::FinishFastTravelTransition,
		DestinationName);
	World->GetTimerManager().SetTimer(FastTravelFinishTimer, FinishDelegate, 0.12f, false);
}

void AAshboundPlayerController::FinishFastTravelTransition(FText DestinationName)
{
	if (PlayerCameraManager)
	{
		PlayerCameraManager->StartCameraFade(1.0f, 0.0f, 0.65f, FLinearColor(0.01f, 0.01f, 0.014f, 1.0f), true, false);
	}
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
	bFastTravelInProgress = false;
	UpdatePlayerInputBlock();
	ApplyUIMode(nullptr, false);
	ShowWorldNotice(
		FText::FromString(TEXT("FAST TRAVEL")),
		FText::Format(FText::FromString(TEXT("Arrived at {0}")), DestinationName));
}
