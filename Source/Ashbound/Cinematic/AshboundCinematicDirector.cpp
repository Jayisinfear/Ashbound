#include "Cinematic/AshboundCinematicDirector.h"
#include "Cinematic/AshboundCinematicWidget.h"
#include "AshboundCharacter.h"
#include "AshboundPlayerController.h"
#include "AI/AshboundEnemy.h"
#include "AI/AshboundBossCharacter.h"
#include "AI/CombatAIComponent.h"
#include "AIController.h"
#include "Animation/AshboundAnimInstance.h"
#include "Combat/PostureComponent.h"
#include "Combat/CombatStateComponent.h"
#include "UI/AshboundHUDWidget.h"
#include "World/AshboundWorldSubsystem.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/World.h"

namespace AshboundCineConst
{
	static const TCHAR* AllDialogueIds[] = {
		TEXT("DLG_Act1_01_Warden_Honor"),
		TEXT("DLG_Act1_02_Kael_BoldWords"),
		TEXT("DLG_Act1_03_Warden_Mercy"),
		TEXT("DLG_Act1_04_Kael_NoBack"),
		TEXT("DLG_Act2_01_Kael_Committed"),
		TEXT("DLG_Act2_02_Sev_ThenCome"),
		TEXT("DLG_Act3_01_Sev_AllTake"),
		TEXT("DLG_Act3_02_Kael_NoBoast"),
		TEXT("DLG_Act3_03_Sev_Oblivion"),
		TEXT("DLG_Act3_04_Kael_Stand"),
		TEXT("DLG_P2_Sev_DoNotDie"),
		TEXT("DLG_Death_Sev_ForNow")
	};

	static bool IsGuardianIntroCutscene(EAshboundCutsceneId CutsceneId)
	{
		return CutsceneId == EAshboundCutsceneId::Guardian_GroveIntro
			|| CutsceneId == EAshboundCutsceneId::Guardian_FoundryIntro
			|| CutsceneId == EAshboundCutsceneId::Guardian_CitadelIntro;
	}

	static bool IsBossIntroCutscene(EAshboundCutsceneId CutsceneId)
	{
		return CutsceneId == EAshboundCutsceneId::Act2_ToriiThreshold
			|| CutsceneId == EAshboundCutsceneId::Act3_SanctumConfrontation
			|| IsGuardianIntroCutscene(CutsceneId);
	}

	static bool HasFacialJawRig(const AActor* Actor)
	{
		if (const ACharacter* Char = Cast<ACharacter>(Actor))
		{
			if (const USkeletalMeshComponent* SM = Char->GetMesh())
			{
				return SM->GetBoneIndex(TEXT("C_jaw")) != INDEX_NONE;
			}
		}
		return false;
	}
}

AAshboundCinematicDirector::AAshboundCinematicDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	KeyFillLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("KeyFillLight"));
	KeyFillLight->SetupAttachment(Root);
	KeyFillLight->SetIntensity(0.0f);
	KeyFillLight->SetAttenuationRadius(480.0f);
	KeyFillLight->SetCastShadows(false);
	KeyFillLight->SetSoftSourceRadius(24.0f);
	KeyFillLight->SetVisibility(false);
}

void AAshboundCinematicDirector::BeginPlay()
{
	Super::BeginPlay();
	LoadLipSyncDatabase();
	LoadPerformanceDatabase();
	OwningPC = Cast<AAshboundPlayerController>(GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr);
	EnsureWidgetsAndCamera();
}

void AAshboundCinematicDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsCutscenePlaying())
	{
		FinishCutscene(true);
	}
	StopAllTrackedVO(true);
	if (CineWidget)
	{
		CineWidget->RemoveFromParent();
		CineWidget = nullptr;
	}
	if (IsValid(CineCamera))
	{
		CineCamera->Destroy();
		CineCamera = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AAshboundCinematicDirector::EnsureWidgetsAndCamera()
{
	if (!OwningPC.IsValid() && GetWorld())
	{
		OwningPC = Cast<AAshboundPlayerController>(GetWorld()->GetFirstPlayerController());
	}
	if (!CineCamera && GetWorld())
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		CineCamera = GetWorld()->SpawnActor<ACineCameraActor>(ACineCameraActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
		if (CineCamera)
		{
			if (UCineCameraComponent* CC = CineCamera->GetCineCameraComponent())
			{
				// Classic 35mm widescreen cinema filmback for dramatic shallow-DoF portraits!
				FCameraFilmbackSettings FB;
				FB.SensorWidth = 36.0f;
				FB.SensorHeight = 20.25f;
				CC->SetFilmback(FB);
				CC->LensSettings.MinFocalLength = 18.0f;
				CC->LensSettings.MaxFocalLength = 135.0f;
				CC->LensSettings.MinFStop = 1.4f;
				CC->FocusSettings.FocusMethod = ECameraFocusMethod::Manual;
				CC->FocusSettings.bDrawDebugFocusPlane = false;
				CC->bConstrainAspectRatio = false; // Letterbox bars are rendered cleanly via Slate widget!
				CC->PostProcessSettings.bOverride_MotionBlurAmount = true;
				CC->PostProcessSettings.MotionBlurAmount = 0.0f;
			}
		}
	}
	if (!CineWidget && OwningPC.IsValid() && OwningPC->IsLocalPlayerController())
	{
		CineWidget = CreateWidget<UAshboundCinematicWidget>(OwningPC.Get(), UAshboundCinematicWidget::StaticClass());
		if (CineWidget)
		{
			CineWidget->AddToViewport(40);
			CineWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
}

void AAshboundCinematicDirector::LoadLipSyncDatabase()
{
	LipSyncMap.Reset();
	const FString FilePath = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/Dialogue_LipSync.txt"));
	FString RawText;
	if (!FFileHelper::LoadFileToString(RawText, *FilePath))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Cinematic] Could not load lip-sync data at %s"), *FilePath);
		return;
	}
	TArray<FString> Lines;
	RawText.ParseIntoArrayLines(Lines, true);
	auto ParseFloatStrict = [](const FString& Token, float& OutVal) -> bool
	{
		const FString Trimmed = Token.TrimStartAndEnd();
		return !Trimmed.IsEmpty() && LexTryParseString(OutVal, *Trimmed) && FMath::IsFinite(OutVal);
	};
	for (const FString& Line : Lines)
	{
		TArray<FString> Cols;
		Line.ParseIntoArray(Cols, TEXT("|"), false);
		if (Cols.Num() < 7)
		{
			continue;
		}
		FLipSyncClipData Data;
		Data.LineId = FName(*Cols[0].TrimStartAndEnd());
		if (Data.LineId.IsNone() ||
			!ParseFloatStrict(Cols[1], Data.DurationSec) || Data.DurationSec <= 0.0f ||
			!ParseFloatStrict(Cols[2], Data.SpeechStartSec) ||
			!ParseFloatStrict(Cols[3], Data.SpeechEndSec) ||
			!ParseFloatStrict(Cols[4], Data.SampleFPS) || Data.SampleFPS <= 0.0f)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Cinematic] Skipping malformed lip-sync header row: %s"), *Cols[0]);
			continue;
		}
		Data.SpeechStartSec = FMath::Clamp(Data.SpeechStartSec, 0.0f, Data.DurationSec);
		Data.SpeechEndSec = FMath::Clamp(Data.SpeechEndSec, Data.SpeechStartSec, Data.DurationSec);

		TArray<FString> AmpTokens, BrtTokens;
		Cols[5].ParseIntoArrayWS(AmpTokens);
		Cols[6].ParseIntoArrayWS(BrtTokens);
		bool bRowValid = AmpTokens.Num() > 0;
		Data.Amp.Reserve(AmpTokens.Num());
		for (const FString& T : AmpTokens)
		{
			float V = 0.0f;
			if (!ParseFloatStrict(T, V)) { bRowValid = false; break; }
			Data.Amp.Add(FMath::Clamp(V, 0.0f, 1.0f));
		}
		Data.Bright.Reserve(Data.Amp.Num());
		for (int32 i = 0; bRowValid && i < Data.Amp.Num(); ++i)
		{
			float V = 0.25f;
			if (BrtTokens.IsValidIndex(i) && !ParseFloatStrict(BrtTokens[i], V)) { bRowValid = false; break; }
			Data.Bright.Add(FMath::Clamp(V, 0.0f, 1.0f));
		}
		if (bRowValid)
		{
			LipSyncMap.Add(Data.LineId, MoveTemp(Data));
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[Cinematic] Skipping malformed lip-sync sample row: %s"), *Cols[0]);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[Cinematic] Loaded %d lip-sync dialogue curves."), LipSyncMap.Num());
}

void AAshboundCinematicDirector::LoadPerformanceDatabase()
{
	PerformanceMap.Reset();
	const FString FilePath = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/Dialogue_Performance.txt"));
	FString RawText;
	if (!FFileHelper::LoadFileToString(RawText, *FilePath))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Cinematic] Could not load performance data at %s"), *FilePath);
		return;
	}
	auto ParseFloatStrict = [](const FString& Token, float& OutVal) -> bool
	{
		const FString Trimmed = Token.TrimStartAndEnd();
		return !Trimmed.IsEmpty() && LexTryParseString(OutVal, *Trimmed) && FMath::IsFinite(OutVal);
	};
	auto ParseChannel = [&](const FString& Col, float MinV, float MaxV, TArray<float>& OutArr) -> bool
	{
		TArray<FString> Toks;
		Col.ParseIntoArrayWS(Toks);
		if (Toks.IsEmpty()) { return false; }
		OutArr.Reserve(Toks.Num());
		for (const FString& T : Toks)
		{
			float V = 0.0f;
			if (!ParseFloatStrict(T, V)) { return false; }
			OutArr.Add(FMath::Clamp(V, MinV, MaxV));
		}
		return true;
	};

	TArray<FString> Lines;
	RawText.ParseIntoArrayLines(Lines, true);
	for (const FString& Line : Lines)
	{
		TArray<FString> Cols;
		Line.ParseIntoArray(Cols, TEXT("|"), false);
		// Format: ID|DUR|FPS|N|16 channels (indices 4..19)
		if (Cols.Num() < 20)
		{
			continue;
		}
		const FName LineId(*Cols[0].TrimStartAndEnd());
		FFacePerformanceClip Clip;
		if (LineId.IsNone() || !ParseFloatStrict(Cols[1], Clip.DurationSec) || Clip.DurationSec <= 0.0f ||
			!ParseFloatStrict(Cols[2], Clip.SampleFPS) || Clip.SampleFPS <= 0.0f)
		{
			continue;
		}
		const bool bOk =
			ParseChannel(Cols[4],  0.0f, 1.0f, Clip.Jaw) &&
			ParseChannel(Cols[5],  0.0f, 1.0f, Clip.Pucker) &&
			ParseChannel(Cols[6],  0.0f, 1.0f, Clip.Wide) &&
			ParseChannel(Cols[7],  0.0f, 1.0f, Clip.Close) &&
			ParseChannel(Cols[8],  0.0f, 1.0f, Clip.FV) &&
			ParseChannel(Cols[9],  0.0f, 1.0f, Clip.Upper) &&
			ParseChannel(Cols[10], 0.0f, 1.0f, Clip.Tongue) &&
			ParseChannel(Cols[11], 0.0f, 1.0f, Clip.BrowRaise) &&
			ParseChannel(Cols[12], 0.0f, 1.0f, Clip.BrowFurrow) &&
			ParseChannel(Cols[13], 0.0f, 1.0f, Clip.Squint) &&
			ParseChannel(Cols[14], -1.0f, 1.0f, Clip.EyeYaw) &&
			ParseChannel(Cols[15], -1.0f, 1.0f, Clip.EyePitch) &&
			ParseChannel(Cols[16], 0.0f, 1.0f, Clip.Blink) &&
			ParseChannel(Cols[17], -1.0f, 1.0f, Clip.HeadNod) &&
			ParseChannel(Cols[18], -1.0f, 1.0f, Clip.HeadTilt) &&
			ParseChannel(Cols[19], -1.0f, 1.0f, Clip.HeadYaw);
		if (bOk)
		{
			PerformanceMap.Add(LineId, MoveTemp(Clip));
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[Cinematic] Skipping malformed performance row: %s"), *LineId.ToString());
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[Cinematic] Loaded %d 16-channel facial performance clips."), PerformanceMap.Num());
}

bool AAshboundCinematicDirector::ValidateDialogueAssets(TArray<FString>& OutErrors) const
{
	bool bAllOk = true;
	for (const TCHAR* IdStr : AshboundCineConst::AllDialogueIds)
	{
		const FName LineId(IdStr);
		if (!LipSyncMap.Contains(LineId))
		{
			OutErrors.Add(FString::Printf(TEXT("Missing lip-sync curve for %s"), IdStr));
			bAllOk = false;
		}
		else if (LipSyncMap[LineId].Amp.Num() < 10)
		{
			OutErrors.Add(FString::Printf(TEXT("Too few lip-sync samples for %s (%d)"), IdStr, LipSyncMap[LineId].Amp.Num()));
			bAllOk = false;
		}
		if (!LoadDialogueWave(LineId))
		{
			OutErrors.Add(FString::Printf(TEXT("Missing USoundWave asset for %s"), IdStr));
			bAllOk = false;
		}
	}
	static const TCHAR* OptionalGuardianSoundPaths[] = {
		TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Sounds/SoundWaves/Kwang_Intro_Question_020.Kwang_Intro_Question_020"),
		TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Sounds/SoundWaves/Kwang_Emote_Taunt_020.Kwang_Emote_Taunt_020"),
		TEXT("/Game/ParagonGreystone/Audio/Wavs/Greystone_Intro_Boast_020.Greystone_Intro_Boast_020"),
		TEXT("/Game/ParagonGreystone/Audio/Wavs/Greystone_Emote_Taunt_010.Greystone_Emote_Taunt_010"),
		TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Sounds/SoundWaves/Sevarog_Catchphrase_040.Sevarog_Catchphrase_040"),
		TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Sounds/SoundWaves/Sevarog_Emote_Taunt_010.Sevarog_Emote_Taunt_010")
	};
	for (const TCHAR* OptPath : OptionalGuardianSoundPaths)
	{
		if (!Cast<USoundBase>(FSoftObjectPath(OptPath).TryLoad()))
		{
			UE_LOG(LogTemp, Warning, TEXT("[Cinematic] Optional guardian VO asset missing: %s"), OptPath);
		}
	}
	return bAllOk;
}

USoundBase* AAshboundCinematicDirector::LoadDialogueWave(FName LineId) const
{
	const FString Path = FString::Printf(TEXT("/Game/Ashbound/Audio/Dialogue/%s.%s"), *LineId.ToString(), *LineId.ToString());
	return LoadObject<USoundBase>(nullptr, *Path);
}

USoundBase* AAshboundCinematicDirector::LoadShotSound(const FAshboundCineShot& Shot) const
{
	if (Shot.DirectSoundPath.IsValid())
	{
		if (USoundBase* DirectWave = Cast<USoundBase>(Shot.DirectSoundPath.TryLoad()))
		{
			return DirectWave;
		}
		UE_LOG(LogTemp, Warning, TEXT("[Cinematic] Failed to load DirectSoundPath %s for line %s"),
			*Shot.DirectSoundPath.ToString(), *Shot.LineId.ToString());
	}
	return LoadDialogueWave(Shot.LineId);
}

float AAshboundCinematicDirector::GetVoiceVolume() const
{
	return OwningPC.IsValid() ? FMath::Clamp(OwningPC->GetDialogueMasterGain(), 0.0f, 1.0f) : 1.0f;
}

void AAshboundCinematicDirector::ResolveCastActors()
{
	if (!GetWorld())
	{
		return;
	}
	PlayerActor = Cast<AAshboundCharacter>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0));
	LeadWardenActor.Reset();
	BossActor = OverrideBossActor.IsValid() ? OverrideBossActor : nullptr;
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		TArray<AAshboundEnemy*> Enemies;
		Reg->GetRegisteredEnemies(Enemies);
		float BestDistToPlayer = BIG_NUMBER;
		const FVector PlayerLoc = PlayerActor.IsValid() ? PlayerActor->GetActorLocation() : FVector(-1620.0f, 0.0f, 100.0f);
		for (AAshboundEnemy* E : Enemies)
		{
			if (!IsValid(E)) { continue; }
			if (AAshboundBossCharacter* B = Cast<AAshboundBossCharacter>(E))
			{
				if (!OverrideBossActor.IsValid())
				{
					BossActor = B;
				}
			}
			else
			{
				const UPostureComponent* P = E->GetPostureComponent();
				if (P && P->IsAlive())
				{
					// Prefer BP_AshboundDummy0 or closest living courtyard warden!
					const bool bIsLead = E->GetName().Contains(TEXT("Dummy0"));
					const float D = bIsLead ? -1.0f : FVector::DistSquared(E->GetActorLocation(), PlayerLoc);
					if (D < BestDistToPlayer)
					{
						BestDistToPlayer = D;
						LeadWardenActor = E;
					}
				}
			}
		}
	}
}

bool AAshboundCinematicDirector::HasPlayedCutscene(EAshboundCutsceneId CutsceneId) const
{
	return PlayedCutscenes.Contains(CutsceneId);
}

void AAshboundCinematicDirector::ResetStoryFlags()
{
	PlayedCutscenes.Reset();
}

void AAshboundCinematicDirector::BuildShotsForCutscene(EAshboundCutsceneId CutsceneId, TArray<FAshboundCineShot>& OutShots) const
{
	OutShots.Reset();

	if (CutsceneId == EAshboundCutsceneId::Act1_CourtyardOath)
	{
		// Shot 1: Wide over-Kael's-shoulder establishing shot toward Warden Jin beneath warm courtyard lanterns.
		{
			FAshboundCineShot S;
			S.LineId = TEXT("DLG_Act1_01_Warden_Honor");
			S.SpeakerName = FText::FromString(TEXT("Warden Jin"));
			S.SubtitleText = FText::FromString(TEXT("Will you fight honorably?"));
			S.SpeakerRole = ECineActorRole::Warden;
			S.FocusRole = ECineActorRole::Warden;
			S.CamLocalStart = FVector(370.0f, -68.0f, 30.0f);
			S.CamLocalEnd = FVector(285.0f, -42.0f, 16.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -16.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, -8.0f);
			S.ReactionStartNorm = 0.58f; S.ReactionDurationSec = 0.48f; S.ReactionNodDeg = 1.1f; S.ReactionTiltDeg = 0.8f; S.ReactionEyeYawDeg = -3.2f; S.ReactionHeadYawDeg = -2.8f;
			S.FocalLengthStart = 38.0f;
			S.FocalLengthEnd = 48.0f;
			S.Aperture = 3.2f;
			S.PreDelaySec = 0.48f;
			S.PostHoldSec = 0.40f;
			S.FillLightIntensity = 1850.0f;
			S.FillLightColor = FLinearColor(1.0f, 0.85f, 0.65f);
			S.FillLocalOffset = FVector(105.0f, 65.0f, 32.0f);
			OutShots.Add(S);
		}
		// Shot 2: Near-front close-up on Kael. Keep his eye-line on Jin just beside the lens.
		{
			FAshboundCineShot S;
			S.LineId = TEXT("DLG_Act1_02_Kael_BoldWords");
			S.SpeakerName = FText::FromString(TEXT("Kael, The Oathsworn"));
			S.SubtitleText = FText::FromString(TEXT("Bold words. Have you the skill to match?"));
			S.SpeakerRole = ECineActorRole::Player;
			S.FocusRole = ECineActorRole::Player;
			S.CamLocalStart = FVector(148.0f, -14.0f, 4.0f);
			S.CamLocalEnd = FVector(124.0f, -10.0f, 2.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -5.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, -3.0f);
			S.ReactionStartNorm = 0.38f; S.ReactionDurationSec = 0.66f; S.ReactionNodDeg = 0.5f; S.ReactionTiltDeg = -2.2f; S.ReactionEyeYawDeg = -4.2f; S.ReactionHeadYawDeg = -3.6f;
			S.FocalLengthStart = 55.0f;
			S.FocalLengthEnd = 64.0f;
			S.Aperture = 2.8f;
			S.PreDelaySec = 0.42f;
			S.PostHoldSec = 0.35f;
			S.FillLightIntensity = 2100.0f;
			S.FillLightColor = FLinearColor(1.0f, 0.86f, 0.66f);
			S.FillLocalOffset = FVector(95.0f, -58.0f, 28.0f);
			OutShots.Add(S);
		}
		// Shot 3: Reverse close-up on Jin, held on Kael's eye-line with a brief weighing glance.
		{
			FAshboundCineShot S;
			S.LineId = TEXT("DLG_Act1_03_Warden_Mercy");
			S.SpeakerName = FText::FromString(TEXT("Warden Jin"));
			S.SubtitleText = FText::FromString(TEXT("I prefer mercy. The sword does not."));
			S.SpeakerRole = ECineActorRole::Warden;
			S.FocusRole = ECineActorRole::Warden;
			S.CamLocalStart = FVector(148.0f, -18.0f, 6.0f);
			S.CamLocalEnd = FVector(122.0f, -12.0f, 3.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -6.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, -4.0f);
			S.ReactionStartNorm = 0.64f; S.ReactionDurationSec = 0.54f; S.ReactionNodDeg = 1.8f; S.ReactionTiltDeg = -0.6f; S.ReactionEyeYawDeg = 2.6f; S.ReactionHeadYawDeg = 2.5f;
			S.FocalLengthStart = 56.0f;
			S.FocalLengthEnd = 66.0f;
			S.Aperture = 2.8f;
			S.PreDelaySec = 0.42f;
			S.PostHoldSec = 0.30f;
			S.FillLightIntensity = 2200.0f;
			S.FillLightColor = FLinearColor(0.84f, 0.90f, 1.0f);
			S.FillLocalOffset = FVector(95.0f, -55.0f, 28.0f);
			OutShots.Add(S);
		}
		// Shot 4: Low heroic push-in; Kael returns his gaze to Jin for the final line before the cut.
		{
			FAshboundCineShot S;
			S.LineId = TEXT("DLG_Act1_04_Kael_NoBack");
			S.SpeakerName = FText::FromString(TEXT("Kael, The Oathsworn"));
			S.SubtitleText = FText::FromString(TEXT("No turning back."));
			S.SpeakerRole = ECineActorRole::Player;
			S.FocusRole = ECineActorRole::Player;
			S.CamLocalStart = FVector(158.0f, -12.0f, -2.0f);
			S.CamLocalEnd = FVector(130.0f, -8.0f, 0.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -5.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, -3.0f);
			S.ReactionStartNorm = 0.56f; S.ReactionDurationSec = 0.58f; S.ReactionNodDeg = 2.8f; S.ReactionTiltDeg = 0.3f; S.ReactionEyeYawDeg = 1.4f; S.ReactionHeadYawDeg = 2.2f;
			S.FocalLengthStart = 50.0f;
			S.FocalLengthEnd = 60.0f;
			S.Aperture = 2.8f;
			S.PreDelaySec = 0.40f;
			S.PostHoldSec = 0.55f;
			S.FillLightIntensity = 1950.0f;
			S.FillLightColor = FLinearColor(1.0f, 0.80f, 0.56f);
			S.FillLocalOffset = FVector(95.0f, 55.0f, 22.0f);
			OutShots.Add(S);
		}
	}
	else if (CutsceneId == EAshboundCutsceneId::Act2_ToriiThreshold)
	{
		// Shot 1: Heroic portrait of Kael speaking to Jin beside the camera axis.
		{
			FAshboundCineShot S;
			S.LineId = TEXT("DLG_Act2_01_Kael_Committed");
			S.SpeakerName = FText::FromString(TEXT("Kael, The Oathsworn"));
			S.SubtitleText = FText::FromString(TEXT("We are committed."));
			S.SpeakerRole = ECineActorRole::Player;
			S.FocusRole = ECineActorRole::Player;
			S.CamLocalStart = FVector(152.0f, -14.0f, 4.0f);
			S.CamLocalEnd = FVector(128.0f, -10.0f, 2.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -5.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, -3.0f);
			S.ReactionStartNorm = 0.52f; S.ReactionDurationSec = 0.56f; S.ReactionNodDeg = 2.1f; S.ReactionTiltDeg = 0.4f; S.ReactionEyeYawDeg = -1.8f; S.ReactionHeadYawDeg = -1.8f;
			S.FocalLengthStart = 52.0f;
			S.FocalLengthEnd = 62.0f;
			S.Aperture = 2.8f;
			S.PreDelaySec = 0.44f;
			S.PostHoldSec = 0.40f;
			S.FillLightIntensity = 2050.0f;
			S.FillLightColor = FLinearColor(1.0f, 0.84f, 0.64f);
			S.FillLocalOffset = FVector(90.0f, -60.0f, 26.0f);
			OutShots.Add(S);
		}
		// Shot 2: Sweeping dolly through the crimson Torii framing towering Sevarog under the moonlit sanctum!
		{
			FAshboundCineShot S;
			S.LineId = TEXT("DLG_Act2_02_Sev_ThenCome");
			S.SpeakerName = FText::FromString(TEXT("Sevarog, Reaper of Ash"));
			S.SubtitleText = FText::FromString(TEXT("Then come."));
			S.SpeakerRole = ECineActorRole::Boss;
			S.FocusRole = ECineActorRole::Boss;
			S.bUseBossAccent = true;
			S.ReactionStartNorm = 0.34f; S.ReactionDurationSec = 0.72f; S.ReactionNodDeg = -1.3f; S.ReactionTiltDeg = 0.6f; S.ReactionEyeYawDeg = 2.8f; S.ReactionHeadYawDeg = 2.1f;
			S.bUseWorldAnchor = true;
			S.WorldCamStart = FVector(-140.0f, 75.0f, 155.0f);
			S.WorldCamEnd = FVector(380.0f, 46.0f, 158.0f);
			S.WorldLookStart = FVector(1080.0f, 0.0f, 198.0f);
			S.WorldLookEnd = FVector(1080.0f, 0.0f, 204.0f);
			S.FocalLengthStart = 36.0f;
			S.FocalLengthEnd = 52.0f;
			S.Aperture = 3.5f;
			S.PreDelaySec = 0.35f;
			S.PostHoldSec = 0.90f;
			S.FillLightIntensity = 3000.0f;
			S.FillLightColor = FLinearColor(0.28f, 0.92f, 0.56f);
			S.FillLocalOffset = FVector(150.0f, 95.0f, 75.0f);
			OutShots.Add(S);
		}
	}
	else if (CutsceneId == EAshboundCutsceneId::Act3_SanctumConfrontation)
	{
		// Shot 1: Low-angle ominous reveal framing Sevarog's silhouette facing directly into the lens!
		{
			FAshboundCineShot S;
			S.LineId = TEXT("DLG_Act3_01_Sev_AllTake");
			S.SpeakerName = FText::FromString(TEXT("Sevarog, Reaper of Ash"));
			S.SubtitleText = FText::FromString(TEXT("All they have, I shall take."));
			S.SpeakerRole = ECineActorRole::Boss;
			S.FocusRole = ECineActorRole::Boss;
			S.bUseBossAccent = true;
			S.ReactionStartNorm = 0.54f; S.ReactionDurationSec = 0.76f; S.ReactionNodDeg = 1.3f; S.ReactionTiltDeg = -0.5f; S.ReactionEyeYawDeg = -2.1f; S.ReactionHeadYawDeg = -1.9f;
			S.bDriveBossArmorMorph = true;
			S.BossMorphStart = 0.0f;
			S.BossMorphEnd = 0.35f;
			S.CamLocalStart = FVector(415.0f, -24.0f, -34.0f);
			S.CamLocalEnd = FVector(310.0f, -12.0f, -8.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -20.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, -4.0f);
			S.FocalLengthStart = 34.0f;
			S.FocalLengthEnd = 46.0f;
			S.Aperture = 3.2f;
			S.PreDelaySec = 0.48f;
			S.PostHoldSec = 0.35f;
			S.FillLightIntensity = 3200.0f;
			S.FillLightColor = FLinearColor(0.26f, 0.92f, 0.55f);
			S.FillLocalOffset = FVector(145.0f, 105.0f, 78.0f);
			OutShots.Add(S);
		}
		// Shot 2: Defiant close-up on Kael, eyes returning to Sevarog just off the lens after the opening beat.
		{
			FAshboundCineShot S;
			S.LineId = TEXT("DLG_Act3_02_Kael_NoBoast");
			S.SpeakerName = FText::FromString(TEXT("Kael, The Oathsworn"));
			S.SubtitleText = FText::FromString(TEXT("Heroes do not boast."));
			S.SpeakerRole = ECineActorRole::Player;
			S.FocusRole = ECineActorRole::Player;
			S.CamLocalStart = FVector(148.0f, -14.0f, 4.0f);
			S.CamLocalEnd = FVector(124.0f, -10.0f, 2.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -5.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, -3.0f);
			S.ReactionStartNorm = 0.46f; S.ReactionDurationSec = 0.58f; S.ReactionNodDeg = 1.7f; S.ReactionTiltDeg = -1.1f; S.ReactionEyeYawDeg = 3.0f; S.ReactionHeadYawDeg = 3.4f;
			S.FocalLengthStart = 56.0f;
			S.FocalLengthEnd = 66.0f;
			S.Aperture = 2.8f;
			S.PreDelaySec = 0.42f;
			S.PostHoldSec = 0.30f;
			S.FillLightIntensity = 2150.0f;
			S.FillLightColor = FLinearColor(1.0f, 0.86f, 0.66f);
			S.FillLocalOffset = FVector(92.0f, -58.0f, 28.0f);
			OutShots.Add(S);
		}
		// Shot 3: Sevarog flares his armor crown open facing straight at the camera!
		{
			FAshboundCineShot S;
			S.LineId = TEXT("DLG_Act3_03_Sev_Oblivion");
			S.SpeakerName = FText::FromString(TEXT("Sevarog, Reaper of Ash"));
			S.SubtitleText = FText::FromString(TEXT("Then you face oblivion."));
			S.SpeakerRole = ECineActorRole::Boss;
			S.FocusRole = ECineActorRole::Boss;
			S.bUseBossAccent = true;
			S.ReactionStartNorm = 0.49f; S.ReactionDurationSec = 0.82f; S.ReactionNodDeg = -1.7f; S.ReactionTiltDeg = 0.9f; S.ReactionEyeYawDeg = 2.7f; S.ReactionHeadYawDeg = 3.0f;
			S.bDriveBossArmorMorph = true;
			S.BossMorphStart = 0.35f;
			S.BossMorphEnd = 1.0f;
			S.CamLocalStart = FVector(285.0f, 26.0f, 10.0f);
			S.CamLocalEnd = FVector(220.0f, 12.0f, 20.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -4.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, 4.0f);
			S.FocalLengthStart = 50.0f;
			S.FocalLengthEnd = 62.0f;
			S.Aperture = 2.8f;
			S.PreDelaySec = 0.44f;
			S.PostHoldSec = 0.35f;
			S.FillLightIntensity = 4200.0f;
			S.FillLightColor = FLinearColor(0.22f, 0.98f, 0.56f);
			S.FillLocalOffset = FVector(135.0f, -80.0f, 72.0f);
			OutShots.Add(S);
		}
		// Shot 4: Kael turns his attention back to Sevarog, then the edit slams into the duel.
		{
			FAshboundCineShot S;
			S.LineId = TEXT("DLG_Act3_04_Kael_Stand");
			S.SpeakerName = FText::FromString(TEXT("Kael, The Oathsworn"));
			S.SubtitleText = FText::FromString(TEXT("Come on, coward. Here I stand."));
			S.SpeakerRole = ECineActorRole::Player;
			S.FocusRole = ECineActorRole::Player;
			S.CamLocalStart = FVector(154.0f, -12.0f, -2.0f);
			S.CamLocalEnd = FVector(126.0f, -8.0f, 0.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -5.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, -3.0f);
			S.ReactionStartNorm = 0.60f; S.ReactionDurationSec = 0.62f; S.ReactionNodDeg = 3.2f; S.ReactionTiltDeg = 0.7f; S.ReactionEyeYawDeg = -1.5f; S.ReactionHeadYawDeg = -2.6f;
			S.FocalLengthStart = 52.0f;
			S.FocalLengthEnd = 64.0f;
			S.Aperture = 2.8f;
			S.PreDelaySec = 0.42f;
			S.PostHoldSec = 0.50f;
			S.FillLightIntensity = 2200.0f;
			S.FillLightColor = FLinearColor(1.0f, 0.84f, 0.62f);
			S.FillLocalOffset = FVector(92.0f, 55.0f, 24.0f);
			OutShots.Add(S);
		}
	}
	else if (CutsceneId == EAshboundCutsceneId::Guardian_GroveIntro)
	{
		// VAEL, FROSTBLADE RONIN (Kwang Frostwalker) — mossy Hollow Grove arches & cold emerald-jade mist.
		// Shot 1: Wide low crane sweep across the Hollow Grove revealing Vael motionless in mist.
		{
			FAshboundCineShot S;
			S.LineId = TEXT("VO_Grove_01_Vael_Steady");
			S.DirectSoundPath = FSoftObjectPath(TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Sounds/SoundWaves/Kwang_Intro_Question_020.Kwang_Intro_Question_020"));
			S.SpeakerName = FText::FromString(TEXT("Vael, Frostblade Ronin"));
			S.SubtitleText = FText::FromString(TEXT("Is your hand steady?"));
			S.SpeakerRole = ECineActorRole::Boss;
			S.FocusRole = ECineActorRole::Boss;
			S.bUseBossAccent = true;
			S.CamLocalStart = FVector(440.0f, -135.0f, -18.0f);
			S.CamLocalEnd = FVector(295.0f, -52.0f, 8.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -18.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, -4.0f);
			S.FocalLengthStart = 35.0f;
			S.FocalLengthEnd = 42.0f;
			S.Aperture = 3.2f;
			S.PreDelaySec = 0.42f;
			S.PostHoldSec = 0.35f;
			S.MinDurationSec = 2.4f;
			S.FillLightIntensity = 360.0f;
			S.FillLightColor = FLinearColor(0.24f, 0.90f, 0.72f);
			S.FillLocalOffset = FVector(125.0f, 85.0f, 42.0f);
			OutShots.Add(S);
		}
		// Shot 2: Tight over-the-shoulder close-up on Vael's frost-corrupted samurai face.
		{
			FAshboundCineShot S;
			S.LineId = TEXT("VO_Grove_02_Vael_Wrath");
			S.DirectSoundPath = FSoftObjectPath(TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Sounds/SoundWaves/Kwang_Emote_Taunt_020.Kwang_Emote_Taunt_020"));
			S.SpeakerName = FText::FromString(TEXT("Vael, Frostblade Ronin"));
			S.SubtitleText = FText::FromString(TEXT("I hope you're ready to face the wrath of my sword."));
			S.SpeakerRole = ECineActorRole::Boss;
			S.FocusRole = ECineActorRole::Boss;
			S.bUseBossAccent = true;
			S.CamLocalStart = FVector(146.0f, -24.0f, 6.0f);
			S.CamLocalEnd = FVector(118.0f, -14.0f, 3.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -4.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, -2.0f);
			S.FocalLengthStart = 65.0f;
			S.FocalLengthEnd = 72.0f;
			S.Aperture = 2.4f;
			S.PreDelaySec = 0.32f;
			S.PostHoldSec = 0.35f;
			S.MinDurationSec = 3.6f;
			S.FillLightIntensity = 400.0f;
			S.FillLightColor = FLinearColor(0.32f, 0.95f, 0.80f);
			S.FillLocalOffset = FVector(100.0f, -62.0f, 32.0f);
			OutShots.Add(S);
		}
	}
	else if (CutsceneId == EAshboundCutsceneId::Guardian_FoundryIntro)
	{
		// ORUN, DRAGONLORD OF ASH (Greystone Dragonlord) — blazing Cinder Foundry furnaces & molten amber.
		// Shot 1: Dramatic low sweeping shot revealing towering Dragonlord Orun.
		{
			FAshboundCineShot S;
			S.LineId = TEXT("VO_Foundry_01_Orun_Challenge");
			S.DirectSoundPath = FSoftObjectPath(TEXT("/Game/ParagonGreystone/Audio/Wavs/Greystone_Intro_Boast_020.Greystone_Intro_Boast_020"));
			S.SpeakerName = FText::FromString(TEXT("Orun, Dragonlord of Ash"));
			S.SubtitleText = FText::FromString(TEXT("Could we not find a real challenge?"));
			S.SpeakerRole = ECineActorRole::Boss;
			S.FocusRole = ECineActorRole::Boss;
			S.bUseBossAccent = true;
			S.CamLocalStart = FVector(430.0f, 125.0f, -42.0f);
			S.CamLocalEnd = FVector(280.0f, 48.0f, -14.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -16.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, -2.0f);
			S.FocalLengthStart = 35.0f;
			S.FocalLengthEnd = 43.0f;
			S.Aperture = 3.2f;
			S.PreDelaySec = 0.42f;
			S.PostHoldSec = 0.35f;
			S.MinDurationSec = 3.5f;
			S.FillLightIntensity = 420.0f;
			S.FillLightColor = FLinearColor(1.0f, 0.56f, 0.18f);
			S.FillLocalOffset = FVector(135.0f, -88.0f, 48.0f);
			OutShots.Add(S);
		}
		// Shot 2: Hero tight low-angle shot looking up at Orun's horned dragon helm & gauntlets.
		{
			FAshboundCineShot S;
			S.LineId = TEXT("VO_Foundry_02_Orun_Try");
			S.DirectSoundPath = FSoftObjectPath(TEXT("/Game/ParagonGreystone/Audio/Wavs/Greystone_Emote_Taunt_010.Greystone_Emote_Taunt_010"));
			S.SpeakerName = FText::FromString(TEXT("Orun, Dragonlord of Ash"));
			S.SubtitleText = FText::FromString(TEXT("Who else wants to try? I've not had this much fun in ages."));
			S.SpeakerRole = ECineActorRole::Boss;
			S.FocusRole = ECineActorRole::Boss;
			S.bUseBossAccent = true;
			S.CamLocalStart = FVector(182.0f, -26.0f, -26.0f);
			S.CamLocalEnd = FVector(142.0f, -16.0f, -16.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -4.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, 2.0f);
			S.FocalLengthStart = 55.0f;
			S.FocalLengthEnd = 62.0f;
			S.Aperture = 2.6f;
			S.PreDelaySec = 0.32f;
			S.PostHoldSec = 0.35f;
			S.MinDurationSec = 5.2f;
			S.FillLightIntensity = 460.0f;
			S.FillLightColor = FLinearColor(1.0f, 0.48f, 0.14f);
			S.FillLocalOffset = FVector(110.0f, 70.0f, 22.0f);
			OutShots.Add(S);
		}
		// Shot 3: Brief reverse close-up on Kael confronting Orun.
		{
			FAshboundCineShot S;
			S.LineId = TEXT("DLG_Act3_02_Kael_NoBoast");
			S.SpeakerName = FText::FromString(TEXT("Kael, The Oathsworn"));
			S.SubtitleText = FText::FromString(TEXT("Heroes do not boast."));
			S.SpeakerRole = ECineActorRole::Player;
			S.FocusRole = ECineActorRole::Player;
			S.CamLocalStart = FVector(148.0f, -16.0f, 4.0f);
			S.CamLocalEnd = FVector(122.0f, -10.0f, 2.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -5.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, -3.0f);
			S.ReactionStartNorm = 0.46f; S.ReactionDurationSec = 0.58f; S.ReactionNodDeg = 1.7f; S.ReactionTiltDeg = -1.1f; S.ReactionEyeYawDeg = 3.0f; S.ReactionHeadYawDeg = 3.4f;
			S.FocalLengthStart = 56.0f;
			S.FocalLengthEnd = 64.0f;
			S.Aperture = 2.8f;
			S.PreDelaySec = 0.28f;
			S.PostHoldSec = 0.45f;
			S.FillLightIntensity = 320.0f;
			S.FillLightColor = FLinearColor(1.0f, 0.72f, 0.42f);
			S.FillLocalOffset = FVector(92.0f, -58.0f, 28.0f);
			OutShots.Add(S);
		}
	}
	else if (CutsceneId == EAshboundCutsceneId::Guardian_CitadelIntro)
	{
		// ITHREN, THE HOLLOW REGENT (Sevarog Chronos) — Gothic cathedral columns & royal violet-gold mist.
		// Shot 1: Towering upward cathedral reveal framing Ithren amid the ruins.
		{
			FAshboundCineShot S;
			S.LineId = TEXT("VO_Citadel_01_Ithren_Eternity");
			S.DirectSoundPath = FSoftObjectPath(TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Sounds/SoundWaves/Sevarog_Catchphrase_040.Sevarog_Catchphrase_040"));
			S.SpeakerName = FText::FromString(TEXT("Ithren, The Hollow Regent"));
			S.SubtitleText = FText::FromString(TEXT("That which has no beginning has no end."));
			S.SpeakerRole = ECineActorRole::Boss;
			S.FocusRole = ECineActorRole::Boss;
			S.bUseBossAccent = true;
			S.CamLocalStart = FVector(470.0f, -68.0f, -66.0f);
			S.CamLocalEnd = FVector(325.0f, -24.0f, -18.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -28.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, -2.0f);
			S.FocalLengthStart = 32.0f;
			S.FocalLengthEnd = 42.0f;
			S.Aperture = 3.2f;
			S.PreDelaySec = 0.45f;
			S.PostHoldSec = 0.35f;
			S.MinDurationSec = 6.5f;
			S.FillLightIntensity = 480.0f;
			S.FillLightColor = FLinearColor(0.76f, 0.56f, 1.0f);
			S.FillLocalOffset = FVector(155.0f, 105.0f, 82.0f);
			OutShots.Add(S);
		}
		// Shot 2: Tight looming close-up on Ithren's veiled hood & colossal astral great-hammer.
		{
			FAshboundCineShot S;
			S.LineId = TEXT("VO_Citadel_02_Ithren_Unworthy");
			S.DirectSoundPath = FSoftObjectPath(TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Sounds/SoundWaves/Sevarog_Emote_Taunt_010.Sevarog_Emote_Taunt_010"));
			S.SpeakerName = FText::FromString(TEXT("Ithren, The Hollow Regent"));
			S.SubtitleText = FText::FromString(TEXT("You are not worthy."));
			S.SpeakerRole = ECineActorRole::Boss;
			S.FocusRole = ECineActorRole::Boss;
			S.bUseBossAccent = true;
			S.CamLocalStart = FVector(265.0f, 34.0f, -8.0f);
			S.CamLocalEnd = FVector(205.0f, 16.0f, 12.0f);
			S.LookOffsetStart = FVector(0.0f, 0.0f, -6.0f);
			S.LookOffsetEnd = FVector(0.0f, 0.0f, 2.0f);
			S.FocalLengthStart = 58.0f;
			S.FocalLengthEnd = 66.0f;
			S.Aperture = 2.6f;
			S.PreDelaySec = 0.34f;
			S.PostHoldSec = 0.35f;
			S.MinDurationSec = 4.0f;
			S.FillLightIntensity = 520.0f;
			S.FillLightColor = FLinearColor(0.95f, 0.78f, 0.36f);
			S.FillLocalOffset = FVector(135.0f, -84.0f, 74.0f);
			OutShots.Add(S);
		}
	}
}

bool AAshboundCinematicDirector::PlayCutsceneForBoss(EAshboundCutsceneId CutsceneId, AActor* TargetBoss)
{
	if (IsCutscenePlaying())
	{
		return false;
	}
	OverrideBossActor = Cast<AAshboundBossCharacter>(TargetBoss);
	const bool bStarted = PlayCutscene(CutsceneId);
	if (!bStarted)
	{
		OverrideBossActor.Reset();
	}
	return bStarted;
}

bool AAshboundCinematicDirector::PlayCutscene(EAshboundCutsceneId CutsceneId, bool bForceReplay)
{
	if (CutsceneId == EAshboundCutsceneId::None || !GetWorld())
	{
		return false;
	}
	if (!bForceReplay && PlayedCutscenes.Contains(CutsceneId))
	{
		return false;
	}
	if (IsCutscenePlaying())
	{
		return false;
	}

	EnsureWidgetsAndCamera();
	ResolveCastActors();
	BuildShotsForCutscene(CutsceneId, ActiveShots);
	if (ActiveShots.IsEmpty() || !CineCamera || !OwningPC.IsValid())
	{
		return false;
	}
	// If Act I has no living warden left, gracefully skip instead of staring at thin air.
	if (CutsceneId == EAshboundCutsceneId::Act1_CourtyardOath && !LeadWardenActor.IsValid())
	{
		return false;
	}
	if (AshboundCineConst::IsBossIntroCutscene(CutsceneId) && !BossActor.IsValid())
	{
		return false;
	}

	bDebugFrozen = false;
	bFloatingSubActive = false;
	if (FloatingVOComp)
	{
		FloatingVOComp->Stop();
		FloatingVOComp->DestroyComponent();
		FloatingVOComp = nullptr;
	}
	ActiveCutscene = CutsceneId;
	PlayedCutscenes.Add(CutsceneId);
	CurrentShotIdx = 0;
	FadeInTimer = 0.35f;
	CachedRestFaceFwdComp.Reset();

	// Save actor transforms and orient speakers cleanly toward one another so faces always catch key light!
	bMovedActorsForStaging = false;
	if (PlayerActor.IsValid())
	{
		SavedPlayerLoc = PlayerActor->GetActorLocation();
		SavedPlayerRot = PlayerActor->GetActorRotation();
		bPreCutscenePlayerInvBlock = PlayerActor->IsInventoryOpen();
		PlayerActor->ClearLockOn();
		PlayerActor->SetInventoryOpen(true);
		if (UCharacterMovementComponent* CMC = PlayerActor->GetCharacterMovement())
		{
			CMC->StopMovementImmediately();
		}
		if (USkeletalMeshComponent* SM = PlayerActor->GetMesh())
		{
			if (UAnimInstance* AI = SM->GetAnimInstance())
			{
				AI->StopAllMontages(0.15f);
			}
		}
	}
	if (LeadWardenActor.IsValid())
	{
		SavedWardenLoc = LeadWardenActor->GetActorLocation();
		SavedWardenRot = LeadWardenActor->GetActorRotation();
	}
	bBossRotationSaved = false;
	if (BossActor.IsValid())
	{
		SavedBossRot = BossActor->GetActorRotation();
		bBossRotationSaved = true;
	}

	if (CutsceneId == EAshboundCutsceneId::Act1_CourtyardOath && PlayerActor.IsValid() && LeadWardenActor.IsValid())
	{
		// Face Kael <-> Warden Jin directly toward each other for clean staging!
		const FVector ToWarden = (LeadWardenActor->GetActorLocation() - PlayerActor->GetActorLocation()).GetSafeNormal2D();
		if (!ToWarden.IsNearlyZero())
		{
			PlayerActor->SetActorRotation(ToWarden.Rotation());
			LeadWardenActor->SetActorRotation((-ToWarden).Rotation());
			bMovedActorsForStaging = true;
		}
		CaptureRestFaceForward(PlayerActor.Get());
		CaptureRestFaceForward(LeadWardenActor.Get());
	}
	else if (AshboundCineConst::IsBossIntroCutscene(CutsceneId) && PlayerActor.IsValid() && BossActor.IsValid())
	{
		const FVector ToBoss = (BossActor->GetActorLocation() - PlayerActor->GetActorLocation()).GetSafeNormal2D();
		if (!ToBoss.IsNearlyZero())
		{
			PlayerActor->SetActorRotation(ToBoss.Rotation());
			BossActor->SetActorRotation((-ToBoss).Rotation());
			bMovedActorsForStaging = true;
		}
		CaptureRestFaceForward(PlayerActor.Get());
		if (AshboundCineConst::HasFacialJawRig(BossActor.Get()))
		{
			CaptureRestFaceForward(BossActor.Get());
		}
	}

	SetAllEnemiesCinematicPaused(true);

	if (OwningPC->IsLocalPlayerController())
	{
		OwningPC->SetDialogueAudioDuck(true);
		OwningPC->SetViewTargetWithBlend(CineCamera, 0.0f);
	}
	OwningPC->SetCinematicHUDHidden(true);

	if (CineWidget)
	{
		CineWidget->SetSubtitleOnlyMode(false);
		CineWidget->SetLetterboxTarget(1.0f);
		CineWidget->SetShowSkipHint(true);
		CineWidget->SetFadeAlpha(0.75f);
	}
	if (KeyFillLight)
	{
		KeyFillLight->SetVisibility(true);
	}

	// Bind Space / Escape once cleanly without wiping unrelated InputComponent bindings.
	if (OwningPC.IsValid())
	{
		EnableInput(OwningPC.Get());
		if (InputComponent && !bSkipBindingsInitialized)
		{
			FInputKeyBinding& SpaceBind = InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AAshboundCinematicDirector::HandleSkipInput);
			SpaceBind.bConsumeInput = true;
			FInputKeyBinding& EscBind = InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AAshboundCinematicDirector::HandleSkipInput);
			EscBind.bConsumeInput = true;
			bSkipBindingsInitialized = true;
		}
	}

	BeginShot(0);
	return true;
}

void AAshboundCinematicDirector::HandleSkipInput()
{
	if (IsCutscenePlaying() && !bDebugFrozen)
	{
		SkipCutscene();
	}
}

void AAshboundCinematicDirector::SkipCutscene()
{
	if (!IsCutscenePlaying())
	{
		return;
	}
	// If Act III was skipped mid-flare, ensure Boss armor morph resets cleanly for Phase I duel start.
	if (ActiveCutscene == EAshboundCutsceneId::Act3_SanctumConfrontation && BossActor.IsValid())
	{
		BossActor->SetArmorMorphStage(0.0f, 0.0f);
	}
	FinishCutscene(true);
}

void AAshboundCinematicDirector::BeginShot(int32 Index)
{
	if (!ActiveShots.IsValidIndex(Index))
	{
		FinishCutscene(false);
		return;
	}
	CurrentShotIdx = Index;
	ShotElapsed = 0.0f;
	bShotVOLaunched = false;

	const FAshboundCineShot& Shot = ActiveShots[Index];
	float AudioDur = Shot.MinDurationSec;
	if (const FLipSyncClipData* Lip = LipSyncMap.Find(Shot.LineId))
	{
		AudioDur = FMath::Max(AudioDur, Lip->SpeechEndSec + 0.55f);
	}
	if (USoundBase* W = LoadShotSound(Shot))
	{
		AudioDur = FMath::Max(AudioDur, W->GetDuration() - 0.15f);
	}
	ShotTotalDuration = Shot.PreDelaySec + AudioDur + Shot.PostHoldSec;

	FadingVOComps.RemoveAll([](const TWeakObjectPtr<UAudioComponent>& Comp)
	{
		return !Comp.IsValid() || !Comp->IsPlaying();
	});
	if (ActiveVOComp)
	{
		// Soft J/L-cut fade so Sevarog's cathedral reverb lingers naturally into Kael's close-up!
		ActiveVOComp->FadeOut(0.35f, 0.0f);
		FadingVOComps.Add(ActiveVOComp);
		ActiveVOComp = nullptr;
	}

	// Put non-speaking face characters into subtle listening mode so they breathe & blink alive!
	ClearAllFaceStates();
	if (PlayerActor.IsValid())
	{
		if (UAshboundAnimInstance* AI = Cast<UAshboundAnimInstance>(PlayerActor->GetMesh() ? PlayerActor->GetMesh()->GetAnimInstance() : nullptr))
		{
			AI->SetCutsceneListening(true, FRotator::ZeroRotator);
		}
	}
	if (LeadWardenActor.IsValid())
	{
		if (UAshboundAnimInstance* AI = Cast<UAshboundAnimInstance>(LeadWardenActor->GetMesh() ? LeadWardenActor->GetMesh()->GetAnimInstance() : nullptr))
		{
			AI->SetCutsceneListening(true, FRotator::ZeroRotator);
		}
	}
	if (BossActor.IsValid() && AshboundCineConst::HasFacialJawRig(BossActor.Get()))
	{
		if (UAshboundAnimInstance* AI = Cast<UAshboundAnimInstance>(BossActor->GetMesh() ? BossActor->GetMesh()->GetAnimInstance() : nullptr))
		{
			AI->SetCutsceneListening(true, FRotator::ZeroRotator);
		}
	}

	if (CineWidget)
	{
		CineWidget->SetSubtitle(Shot.SpeakerName, Shot.SubtitleText, Shot.bUseBossAccent);
	}

	// Capture unmodified rest face direction before enabling head gaze so idle twist is fully canceled out!
	if (ACharacter* SpeakerChar = Cast<ACharacter>(GetRoleActor(Shot.SpeakerRole)))
	{
		CaptureRestFaceForward(SpeakerChar);
	}
	UpdateShotCameraAndLighting(Shot, 0.0f);
}

void AAshboundCinematicDirector::CaptureRestFaceForward(ACharacter* Char)
{
	if (!Char || !Char->GetMesh())
	{
		return;
	}
	USkeletalMeshComponent* SM = Char->GetMesh();
	UAshboundAnimInstance* AI = Cast<UAshboundAnimInstance>(SM->GetAnimInstance());
	if (!AI || !AI->GetAppliedHeadRot().IsNearlyZero())
	{
		return;
	}
	if (CachedRestFaceFwdComp.Contains(Char))
	{
		return;
	}
	if (SM->DoesSocketExist(TEXT("L_eye")) && SM->DoesSocketExist(TEXT("R_eye")))
	{
		// Exact artist-rigged eye-line forward vector in component space (handles Greystone & Kwang idle twists!).
		const FVector EyeL = SM->GetSocketLocation(TEXT("L_eye"));
		const FVector EyeR = SM->GetSocketLocation(TEXT("R_eye"));
		const FVector LeftAxisWorld = (EyeL - EyeR).GetSafeNormal();
		FVector UpAxisWorld = FVector::UpVector;
		if (SM->DoesSocketExist(TEXT("L_brow_mid")) && SM->DoesSocketExist(TEXT("R_brow_mid")) &&
			SM->DoesSocketExist(TEXT("L_lip_corner")) && SM->DoesSocketExist(TEXT("R_lip_corner")))
		{
			const FVector BrowMid = 0.5f * (SM->GetSocketLocation(TEXT("L_brow_mid")) + SM->GetSocketLocation(TEXT("R_brow_mid")));
			const FVector LipMid = 0.5f * (SM->GetSocketLocation(TEXT("L_lip_corner")) + SM->GetSocketLocation(TEXT("R_lip_corner")));
			const FVector RawUp = (BrowMid - LipMid).GetSafeNormal();
			if (!RawUp.IsNearlyZero())
			{
				UpAxisWorld = RawUp;
			}
		}
		// UE left-handed: Cross(Up, CharacterLeft) == nose forward!
		const FVector FaceFwdWorld = FVector::CrossProduct(UpAxisWorld, LeftAxisWorld).GetSafeNormal();
		if (!FaceFwdWorld.IsNearlyZero())
		{
			const FVector FaceFwdComp = SM->GetComponentTransform().InverseTransformVectorNoScale(FaceFwdWorld).GetSafeNormal();
			CachedRestFaceFwdComp.Add(Char, FaceFwdComp);
		}
	}
}

void AAshboundCinematicDirector::UpdateSpeakerGazeToCamera(const FAshboundCineShot& Shot, const FVector& CamPos, bool bSnapImmediate)
{
	AActor* Speaker = GetRoleActor(Shot.SpeakerRole);
	if (!Speaker)
	{
		return;
	}
	const ECineActorRole PartnerRole = (Shot.SpeakerRole == ECineActorRole::Player)
		? (AshboundCineConst::IsBossIntroCutscene(ActiveCutscene) ? ECineActorRole::Boss : ECineActorRole::Warden)
		: ECineActorRole::Player;
	AActor* ConversationPartner = GetRoleActor(PartnerRole);
	const FVector GazePoint = ConversationPartner
		? GetActorHeadWorldLocation(ConversationPartner, PartnerRole == ECineActorRole::Boss ? 195.0f : 158.0f)
		: CamPos + (CineCamera ? CineCamera->GetActorRightVector() : FVector::RightVector) * 22.0f + FVector::UpVector * 5.0f;
	if (Shot.SpeakerRole == ECineActorRole::Boss && !AshboundCineConst::HasFacialJawRig(Speaker))
	{
		// Sevarog has no facial rig (no C_jaw bone); orient his hood and torso toward the other speaker, not the lens.
		FVector ToPartner = GazePoint - Speaker->GetActorLocation();
		ToPartner.Z = 0.0f;
		if (!ToPartner.IsNearlyZero())
		{
			const FRotator DesiredRot = ToPartner.Rotation();
			if (bSnapImmediate)
			{
				Speaker->SetActorRotation(DesiredRot);
			}
			else
			{
				const float Dt = GetWorld() ? FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.0f, 0.08f) : 0.016f;
				Speaker->SetActorRotation(FMath::RInterpTo(Speaker->GetActorRotation(), DesiredRot, Dt, 7.0f));
			}
		}
		return;
	}
	if (Shot.SpeakerRole == ECineActorRole::Boss)
	{
		// Kwang & Greystone bosses have facial rigs; orient torso cleanly toward Kael/camera while also driving head gaze below.
		FVector ToPartner = GazePoint - Speaker->GetActorLocation();
		ToPartner.Z = 0.0f;
		if (!ToPartner.IsNearlyZero())
		{
			const FRotator DesiredRot = ToPartner.Rotation();
			if (bSnapImmediate)
			{
				Speaker->SetActorRotation(DesiredRot);
			}
			else
			{
				const float Dt = GetWorld() ? FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.0f, 0.08f) : 0.016f;
				Speaker->SetActorRotation(FMath::RInterpTo(Speaker->GetActorRotation(), DesiredRot, Dt, 6.0f));
			}
		}
	}
	ACharacter* Char = Cast<ACharacter>(Speaker);
	if (!Char || !Char->GetMesh())
	{
		return;
	}
	USkeletalMeshComponent* SM = Char->GetMesh();
	UAshboundAnimInstance* AI = Cast<UAshboundAnimInstance>(SM->GetAnimInstance());
	if (!AI)
	{
		return;
	}

	// Closed-form ReplaceExisting head target in Mesh Component Space (zero feedback loop, zero idle wandering!).
	// On both Paragon Greystone and Kwang skeletons, local +Y = nose forward and local +X = top of head (up).
	const FVector PivotWorld = SM->DoesSocketExist(TEXT("head"))
		? SM->GetSocketLocation(TEXT("head"))
		: GetActorHeadWorldLocation(Char, 158.0f);
	// In a dialogue close-up, look at the scene partner just off lens. The camera is
	// a fallback for solo lines, not the default target for every speaker.
	const FVector ToCamWorld = (GazePoint - PivotWorld).GetSafeNormal();
	if (ToCamWorld.IsNearlyZero())
	{
		return;
	}
	const FVector ToCamComp = SM->GetComponentTransform().InverseTransformVectorNoScale(ToCamWorld).GetSafeNormal();
	const FRotator RawCompRot = ToCamComp.Rotation();
	// Mesh forward axis in component space is +Y (Yaw = +90 deg). Clamp cleanly relative to body forward.
	const float RelYaw = FMath::Clamp(FMath::FindDeltaAngleDegrees(90.0f, RawCompRot.Yaw), -42.0f, 42.0f);
	const float RelPitch = FMath::Clamp(RawCompRot.Pitch, -18.0f, 18.0f);
	const FVector ClampedFwdComp = FRotator(RelPitch, 90.0f + RelYaw, 0.0f).Vector().GetSafeNormal();
	// Note: Paragon head bone uses +Y nose forward and +X up; FRotationMatrix::MakeFromYX(YAxis, XAxis) matches it!
	const FRotator TargetHeadCompRot = FRotationMatrix::MakeFromYX(ClampedFwdComp, FVector::UpVector).Rotator();
	AI->SetCutsceneGazeTarget(true, TargetHeadCompRot, bSnapImmediate);
}

void AAshboundCinematicDirector::UpdateListenerGaze(const FAshboundCineShot& Shot, bool bSnapImmediate)
{
	AActor* Speaker = GetRoleActor(Shot.SpeakerRole);
	AActor* Listener = (Shot.SpeakerRole == ECineActorRole::Player)
		? GetRoleActor(AshboundCineConst::IsBossIntroCutscene(ActiveCutscene) ? ECineActorRole::Boss : ECineActorRole::Warden)
		: GetRoleActor(ECineActorRole::Player);
	ACharacter* ListenerChar = Cast<ACharacter>(Listener);
	if (!Speaker || !ListenerChar || !ListenerChar->GetMesh())
	{
		return;
	}
	if (Shot.SpeakerRole == ECineActorRole::Player && AshboundCineConst::IsBossIntroCutscene(ActiveCutscene) && !AshboundCineConst::HasFacialJawRig(ListenerChar))
	{
		return;
	}

	UAshboundAnimInstance* AI = Cast<UAshboundAnimInstance>(ListenerChar->GetMesh()->GetAnimInstance());
	if (!AI)
	{
		return;
	}

	const FVector TargetPoint = GetActorHeadWorldLocation(Speaker, Shot.SpeakerRole == ECineActorRole::Boss ? 195.0f : 158.0f);
	const FVector PivotWorld = ListenerChar->GetMesh()->DoesSocketExist(TEXT("head"))
		? ListenerChar->GetMesh()->GetSocketLocation(TEXT("head"))
		: GetActorHeadWorldLocation(ListenerChar, 158.0f);
	const FVector ToTargetComp = ListenerChar->GetMesh()->GetComponentTransform()
		.InverseTransformVectorNoScale((TargetPoint - PivotWorld).GetSafeNormal()).GetSafeNormal();
	if (ToTargetComp.IsNearlyZero())
	{
		return;
	}

	const FRotator RawCompRot = ToTargetComp.Rotation();
	const float RelYaw = FMath::Clamp(FMath::FindDeltaAngleDegrees(90.0f, RawCompRot.Yaw), -48.0f, 48.0f);
	const float RelPitch = FMath::Clamp(RawCompRot.Pitch, -22.0f, 22.0f);
	const FVector ClampedFwdComp = FRotator(RelPitch, 90.0f + RelYaw, 0.0f).Vector().GetSafeNormal();
	const FRotator TargetHeadCompRot = FRotationMatrix::MakeFromYX(ClampedFwdComp, FVector::UpVector).Rotator();
	AI->SetCutsceneGazeTarget(true, TargetHeadCompRot, bSnapImmediate);
}

void AAshboundCinematicDirector::TriggerSpeakerLipSync(const FAshboundCineShot& Shot)
{
	if (USoundBase* Wave = LoadShotSound(Shot))
	{
		ActiveVOComp = UGameplayStatics::SpawnSound2D(GetWorld(), Wave, GetVoiceVolume(), 1.0f, 0.0f, nullptr, false, true);
		if (ActiveVOComp)
		{
			ActiveVOComp->bIsUISound = true;
		}
	}
	AActor* Speaker = GetRoleActor(Shot.SpeakerRole);
	if (Shot.SpeakerRole == ECineActorRole::Boss && !AshboundCineConst::HasFacialJawRig(Speaker))
	{
		return;
	}
	ACharacter* Char = Cast<ACharacter>(Speaker);
	UAshboundAnimInstance* AI = (Char && Char->GetMesh()) ? Cast<UAshboundAnimInstance>(Char->GetMesh()->GetAnimInstance()) : nullptr;
	if (!AI)
	{
		return;
	}
	bool bMatchedClip = false;
	if (const FFacePerformanceClip* Perf = PerformanceMap.Find(Shot.LineId); Perf && Perf->IsValid())
	{
		AI->PlayDialoguePerformance(*Perf);
		bMatchedClip = true;
	}
	else if (const FLipSyncClipData* Lip = LipSyncMap.Find(Shot.LineId); Lip && Lip->Amp.Num() > 0)
	{
		AI->PlayDialogueLipSync(Lip->Amp, Lip->Bright, Lip->SampleFPS, Lip->DurationSec, FRotator::ZeroRotator);
		bMatchedClip = true;
	}
	if (bMatchedClip)
	{
		AI->SetCutsceneReactionCue(Shot.ReactionStartNorm, Shot.ReactionDurationSec,
			Shot.ReactionNodDeg, Shot.ReactionTiltDeg, Shot.ReactionEyeYawDeg, Shot.ReactionHeadYawDeg);
	}
}

AActor* AAshboundCinematicDirector::GetRoleActor(ECineActorRole TargetRole) const
{
	switch (TargetRole)
	{
	case ECineActorRole::Player: return PlayerActor.Get();
	case ECineActorRole::Warden: return LeadWardenActor.Get();
	case ECineActorRole::Boss:   return BossActor.Get();
	default: return nullptr;
	}
}

FVector AAshboundCinematicDirector::GetActorBasisForward(ECineActorRole TargetRole) const
{
	if (const AActor* A = GetRoleActor(TargetRole))
	{
		const FVector Fwd = A->GetActorForwardVector().GetSafeNormal2D();
		if (!Fwd.IsNearlyZero()) { return Fwd; }
	}
	return FVector(1.0f, 0.0f, 0.0f);
}

FVector AAshboundCinematicDirector::GetActorHeadWorldLocation(AActor* Actor, float FallbackZ) const
{
	if (!Actor)
	{
		return FVector(0.0f, 0.0f, FallbackZ);
	}
	if (const ACharacter* Char = Cast<ACharacter>(Actor))
	{
		if (const USkeletalMeshComponent* SM = Char->GetMesh())
		{
			if (SM->DoesSocketExist(TEXT("head")))
			{
				return SM->GetSocketLocation(TEXT("head"));
			}
		}
	}
	return Actor->GetActorLocation() + FVector(0.0f, 0.0f, FallbackZ * 0.45f);
}

void AAshboundCinematicDirector::UpdateShotCameraAndLighting(const FAshboundCineShot& Shot, float Alpha)
{
	if (!CineCamera)
	{
		return;
	}
	const float EaseA = FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp(Alpha, 0.0f, 1.0f), 1.85f);

	FVector CamPos = FVector::ZeroVector;
	FVector LookPos = FVector::ZeroVector;

	if (Shot.bUseWorldAnchor)
	{
		CamPos = FMath::Lerp(Shot.WorldCamStart, Shot.WorldCamEnd, EaseA);
		LookPos = FMath::Lerp(Shot.WorldLookStart, Shot.WorldLookEnd, EaseA);
	}
	else
	{
		AActor* Focus = GetRoleActor(Shot.FocusRole);
		const FVector Fwd = GetActorBasisForward(Shot.FocusRole);
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd).GetSafeNormal();
		const float FallbackH = (Shot.FocusRole == ECineActorRole::Boss) ? 195.0f : 158.0f;
		const FVector HeadPos = GetActorHeadWorldLocation(Focus, FallbackH);

		const FVector LocalCam = FMath::Lerp(Shot.CamLocalStart, Shot.CamLocalEnd, EaseA);
		const FVector LocalLook = FMath::Lerp(Shot.LookOffsetStart, Shot.LookOffsetEnd, EaseA);
		CamPos = HeadPos + Fwd * LocalCam.X + Right * LocalCam.Y + FVector::UpVector * LocalCam.Z;
		LookPos = HeadPos + Fwd * LocalLook.X + Right * LocalLook.Y + FVector::UpVector * LocalLook.Z;
	}

	// Subtle Steadicam handheld breathing drift so frames feel alive like real film photography!
	const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : ShotElapsed;
	const FVector Drift = bDebugFrozen ? FVector::ZeroVector : FVector(
		FMath::Sin(T * 1.15f) * 0.55f,
		FMath::Cos(T * 0.87f) * 0.70f,
		FMath::Sin(T * 1.48f) * 0.45f);
	CamPos += Drift;

	// Prevent static trees, walls, or ruin pillars from blocking the cinematic shot line-of-sight!
	// Trace ECC_WorldStatic only (never WorldDynamic weapons/triggers/props!) and keep a safe minimum distance so
	// CamPos can NEVER collapse onto LookPos or jump directly above the speaker's head.
	FVector FallbackLookDir = CineCamera->GetActorForwardVector().GetSafeNormal();
	if (FallbackLookDir.IsNearlyZero()) { FallbackLookDir = FVector::ForwardVector; }
	if (!bDebugFrozen && GetWorld())
	{
		FHitResult CamHit;
		FCollisionQueryParams CamQuery(SCENE_QUERY_STAT(AshboundCineLOS), false, CineCamera);
		if (PlayerActor.IsValid()) { CamQuery.AddIgnoredActor(PlayerActor.Get()); }
		if (BossActor.IsValid()) { CamQuery.AddIgnoredActor(BossActor.Get()); }
		if (LeadWardenActor.IsValid()) { CamQuery.AddIgnoredActor(LeadWardenActor.Get()); }
		const FVector ToCam = CamPos - LookPos;
		const float Dist = ToCam.Size();
		if (Dist > KINDA_SMALL_NUMBER) { FallbackLookDir = -(ToCam / Dist); }
		if (Dist > 90.0f && GetWorld()->LineTraceSingleByChannel(CamHit, LookPos, CamPos, ECC_WorldStatic, CamQuery))
		{
			if (CamHit.Distance > 36.0f)
			{
				constexpr float MinSafeDist = 85.0f;
				constexpr float HitClearance = 24.0f;
				const float AvailableSafeDist = CamHit.Distance - HitClearance;
				const FVector DirFromLook = ToCam / Dist;
				if (AvailableSafeDist >= MinSafeDist)
				{
					CamPos = LookPos + DirFromLook * FMath::Max(MinSafeDist, AvailableSafeDist);
				}
				else
				{
					CamPos = CamHit.Location - DirFromLook * HitClearance;
				}
			}
		}
		// Keep low-angle camera shots safely above the ground plane (+35 cm clearance) ONLY below waist height.
		FHitResult FloorHit;
		if (GetWorld()->LineTraceSingleByChannel(
				FloorHit,
				CamPos + FVector(0.0f, 0.0f, 40.0f),
				CamPos - FVector(0.0f, 0.0f, 160.0f),
				ECC_WorldStatic,
				CamQuery)
			&& FloorHit.ImpactNormal.Z > 0.65f
			&& FloorHit.ImpactPoint.Z < LookPos.Z - 40.0f)
		{
			const float MinCamZ = FloorHit.ImpactPoint.Z + 35.0f;
			if (CamPos.Z < MinCamZ)
			{
				CamPos.Z = MinCamZ;
			}
		}
	}

	const FVector LookDelta = LookPos - CamPos;
	const FRotator LookRot = LookDelta.IsNearlyZero() ? FallbackLookDir.Rotation() : LookDelta.Rotation();
	CineCamera->SetActorLocationAndRotation(CamPos, LookRot);

	if (UCineCameraComponent* CC = CineCamera->GetCineCameraComponent())
	{
		CC->CurrentFocalLength = FMath::Lerp(Shot.FocalLengthStart, Shot.FocalLengthEnd, EaseA);
		CC->CurrentAperture = Shot.Aperture;
		CC->FocusSettings.ManualFocusDistance = FMath::Max(25.0f, FVector::Dist(CamPos, LookPos));
	}

	// Aim the speaker slightly beside lens and let the listener follow the speaker.
	UpdateSpeakerGazeToCamera(Shot, CamPos, bDebugFrozen);
	UpdateListenerGaze(Shot, bDebugFrozen);

	// Sculpt active speaker's face with soft key/rim bounce light!
	if (KeyFillLight)
	{
		AActor* LightTarget = GetRoleActor(Shot.SpeakerRole != ECineActorRole::None ? Shot.SpeakerRole : Shot.FocusRole);
		if (LightTarget && Shot.FillLightIntensity > 1.0f)
		{
			const FVector Fwd = GetActorBasisForward(Shot.SpeakerRole != ECineActorRole::None ? Shot.SpeakerRole : Shot.FocusRole);
			const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd).GetSafeNormal();
			const FVector HeadPos = GetActorHeadWorldLocation(LightTarget, Shot.SpeakerRole == ECineActorRole::Boss ? 195.0f : 158.0f);
			const FVector LightPos = HeadPos + Fwd * Shot.FillLocalOffset.X + Right * Shot.FillLocalOffset.Y + FVector::UpVector * Shot.FillLocalOffset.Z;
			KeyFillLight->SetWorldLocation(LightPos);
			KeyFillLight->SetLightColor(Shot.FillLightColor);
			KeyFillLight->SetIntensity(Shot.FillLightIntensity);
			KeyFillLight->SetVisibility(true);
		}
		else
		{
			KeyFillLight->SetVisibility(false);
		}
	}

	// Sevarog armor-crown morph flare during Act III!
	if (Shot.bDriveBossArmorMorph && BossActor.IsValid())
	{
		const float MorphW = FMath::Lerp(Shot.BossMorphStart, Shot.BossMorphEnd, EaseA);
		BossActor->SetArmorMorphStage(MorphW, MorphW);
	}
}

void AAshboundCinematicDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float RealDt = FMath::Clamp(DeltaSeconds, 0.0f, 0.08f);
	if (CineWidget)
	{
		CineWidget->TickAnimation(RealDt);
	}

	if (bFloatingSubActive)
	{
		FloatingSubTimer -= RealDt;
		if (FloatingSubTimer <= 0.0f)
		{
			bFloatingSubActive = false;
			if (CineWidget && !IsCutscenePlaying())
			{
				CineWidget->ClearSubtitle();
			}
		}
	}

	if (!IsCutscenePlaying())
	{
		return;
	}
	if (bDebugFrozen)
	{
		// Keep live head/eye gaze locked onto the camera while shot progression stays frozen!
		if (ActiveShots.IsValidIndex(CurrentShotIdx) && CineCamera)
		{
			UpdateSpeakerGazeToCamera(ActiveShots[CurrentShotIdx], CineCamera->GetActorLocation(), true);
		}
		return;
	}

	if (FadeInTimer > 0.0f)
	{
		FadeInTimer = FMath::Max(0.0f, FadeInTimer - RealDt);
		if (CineWidget)
		{
			CineWidget->SetFadeAlpha((FadeInTimer / 0.35f) * 0.75f);
		}
	}

	if (!ActiveShots.IsValidIndex(CurrentShotIdx))
	{
		FinishCutscene(false);
		return;
	}

	const FAshboundCineShot& Shot = ActiveShots[CurrentShotIdx];
	ShotElapsed += RealDt;

	if (!bShotVOLaunched && ShotElapsed >= Shot.PreDelaySec)
	{
		bShotVOLaunched = true;
		TriggerSpeakerLipSync(Shot);
	}

	const float NormA = (ShotTotalDuration > 0.05f) ? FMath::Clamp(ShotElapsed / ShotTotalDuration, 0.0f, 1.0f) : 1.0f;
	UpdateShotCameraAndLighting(Shot, NormA);

	if (ShotElapsed >= ShotTotalDuration)
	{
		if (CurrentShotIdx + 1 < ActiveShots.Num())
		{
			BeginShot(CurrentShotIdx + 1);
		}
		else
		{
			FinishCutscene(false);
		}
	}
}

void AAshboundCinematicDirector::FinishCutscene(bool bWasSkipped)
{
	const EAshboundCutsceneId FinishedId = ActiveCutscene;
	ActiveCutscene = EAshboundCutsceneId::None;
	bDebugFrozen = false;

	StopAllTrackedVO(bWasSkipped);
	ClearAllFaceStates();
	CachedRestFaceFwdComp.Reset();

	if (KeyFillLight)
	{
		KeyFillLight->SetVisibility(false);
	}
	if (CineWidget)
	{
		CineWidget->ClearSubtitle();
		CineWidget->SetShowSkipHint(false);
		CineWidget->SetLetterboxTarget(0.0f);
		CineWidget->SetFadeAlpha(0.0f);
	}

	DisableInput(OwningPC.Get());
	if (OwningPC.IsValid())
	{
		OwningPC->SetDialogueAudioDuck(false);
		OwningPC->SetCinematicHUDHidden(false);
		if (PlayerActor.IsValid())
		{
			OwningPC->SetViewTargetWithBlend(PlayerActor.Get(), bWasSkipped ? 0.25f : 0.55f, VTBlend_Cubic);
		}
	}
	if (PlayerActor.IsValid())
	{
		PlayerActor->SetInventoryOpen(bPreCutscenePlayerInvBlock);
	}
	SetAllEnemiesCinematicPaused(false);

	// Restore NPC rotations cleanly; keep Kael (and Guardian bosses) facing their opponent for immediate duel sightlines.
	if (bBossRotationSaved && BossActor.IsValid() && !AshboundCineConst::IsGuardianIntroCutscene(FinishedId))
	{
		BossActor->SetActorRotation(SavedBossRot);
	}
	bBossRotationSaved = false;
	OverrideBossActor.Reset();
	if (bMovedActorsForStaging)
	{
		if (LeadWardenActor.IsValid())
		{
			LeadWardenActor->SetActorRotation(SavedWardenRot);
		}
		if (FinishedId == EAshboundCutsceneId::Act2_ToriiThreshold && PlayerActor.IsValid())
		{
			PlayerActor->SetActorRotation(SavedPlayerRot);
		}
	}
	bMovedActorsForStaging = false;

	UE_LOG(LogTemp, Display, TEXT("[Cinematic] Finished cutscene %d (skipped=%d)"), static_cast<int32>(FinishedId), bWasSkipped ? 1 : 0);
	OnCutsceneFinished.Broadcast(FinishedId);
}

void AAshboundCinematicDirector::StopAllTrackedVO(bool bStopFading)
{
	if (ActiveVOComp)
	{
		ActiveVOComp->Stop();
		ActiveVOComp->DestroyComponent();
		ActiveVOComp = nullptr;
	}
	if (FloatingVOComp)
	{
		FloatingVOComp->Stop();
		FloatingVOComp->DestroyComponent();
		FloatingVOComp = nullptr;
	}
	if (bStopFading)
	{
		for (TWeakObjectPtr<UAudioComponent>& WeakComp : FadingVOComps)
		{
			if (UAudioComponent* Comp = WeakComp.Get())
			{
				Comp->Stop();
			}
		}
		FadingVOComps.Reset();
	}
}

void AAshboundCinematicDirector::SetActiveVoiceVolume(float Gain)
{
	const float Clamped = FMath::Clamp(Gain, 0.0f, 1.0f);
	if (ActiveVOComp && ActiveVOComp->IsPlaying())
	{
		ActiveVOComp->SetVolumeMultiplier(Clamped);
	}
	if (FloatingVOComp && FloatingVOComp->IsPlaying())
	{
		const float Duck = OwningPC.IsValid() ? OwningPC->GetDialogueDuckScale() : 1.0f;
		FloatingVOComp->SetVolumeMultiplier(Clamped * Duck * 0.92f);
	}
}

void AAshboundCinematicDirector::PlayFloatingVoiceBeat(FName LineId, const FText& SpeakerName, const FText& SubtitleText, bool bIsBossAccent)
{
	if (IsCutscenePlaying() || !GetWorld())
	{
		return;
	}
	EnsureWidgetsAndCamera();
	if (FloatingVOComp)
	{
		FloatingVOComp->Stop();
		FloatingVOComp->DestroyComponent();
		FloatingVOComp = nullptr;
	}
	if (USoundBase* Wave = LoadDialogueWave(LineId))
	{
		const float Duck = OwningPC.IsValid() ? OwningPC->GetDialogueDuckScale() : 1.0f;
		FloatingVOComp = UGameplayStatics::SpawnSound2D(GetWorld(), Wave, GetVoiceVolume() * Duck * 0.92f, 1.0f, 0.0f, nullptr, false, true);
		if (FloatingVOComp)
		{
			FloatingVOComp->bIsUISound = true;
		}
	}
	float Dur = 3.8f;
	if (const FLipSyncClipData* Lip = LipSyncMap.Find(LineId))
	{
		Dur = FMath::Max(Lip->SpeechEndSec + 0.85f, 2.8f);
	}
	if (CineWidget)
	{
		CineWidget->SetSubtitleOnlyMode(true);
		CineWidget->SetSubtitle(SpeakerName, SubtitleText, bIsBossAccent);
	}
	FloatingSubTimer = Dur;
	bFloatingSubActive = true;
}

void AAshboundCinematicDirector::SetSubtitleScale(float Scale)
{
	if (CineWidget)
	{
		CineWidget->SetSubtitleScale(Scale);
	}
}

void AAshboundCinematicDirector::SetAllEnemiesCinematicPaused(bool bPaused)
{
	auto SetEnemyPaused = [bPaused](AAshboundEnemy* E)
	{
		if (!IsValid(E)) { return; }
		if (UCombatAIComponent* AI = E->GetCombatAIComponent())
		{
			AI->SetCinematicPaused(bPaused);
		}
		if (bPaused)
		{
			if (AAIController* AIC = Cast<AAIController>(E->GetController()))
			{
				AIC->StopMovement();
			}
			if (UCharacterMovementComponent* CMC = E->GetCharacterMovement())
			{
				CMC->StopMovementImmediately();
			}
		}
	};

	bool bPausedBoss = false;
	if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
	{
		TArray<AAshboundEnemy*> Enemies;
		Reg->GetRegisteredEnemies(Enemies);
		for (AAshboundEnemy* E : Enemies)
		{
			if (E == BossActor.Get()) { bPausedBoss = true; }
			SetEnemyPaused(E);
		}
	}
	if (!bPausedBoss && BossActor.IsValid())
	{
		SetEnemyPaused(BossActor.Get());
	}
}

void AAshboundCinematicDirector::ClearAllFaceStates()
{
	if (PlayerActor.IsValid())
	{
		if (UAshboundAnimInstance* AI = Cast<UAshboundAnimInstance>(PlayerActor->GetMesh() ? PlayerActor->GetMesh()->GetAnimInstance() : nullptr))
		{
			AI->StopDialogueLipSync();
			AI->SetCutsceneListening(false);
		}
	}
	if (LeadWardenActor.IsValid())
	{
		if (UAshboundAnimInstance* AI = Cast<UAshboundAnimInstance>(LeadWardenActor->GetMesh() ? LeadWardenActor->GetMesh()->GetAnimInstance() : nullptr))
		{
			AI->StopDialogueLipSync();
			AI->SetCutsceneListening(false);
		}
	}
	if (BossActor.IsValid() && AshboundCineConst::HasFacialJawRig(BossActor.Get()))
	{
		if (UAshboundAnimInstance* AI = Cast<UAshboundAnimInstance>(BossActor->GetMesh() ? BossActor->GetMesh()->GetAnimInstance() : nullptr))
		{
			AI->StopDialogueLipSync();
			AI->SetCutsceneListening(false);
		}
	}
}

void AAshboundCinematicDirector::DebugFreezeShot(EAshboundCutsceneId CutsceneId, int32 ShotIndex, float NormalizedTime, float ForcedJawOpen)
{
	if (IsCutscenePlaying() && !bDebugFrozen)
	{
		FinishCutscene(true);
	}
	EnsureWidgetsAndCamera();
	ResolveCastActors();
	BuildShotsForCutscene(CutsceneId, ActiveShots);
	if (!ActiveShots.IsValidIndex(ShotIndex) || !CineCamera)
	{
		return;
	}
	if (!bMovedActorsForStaging)
	{
		if (PlayerActor.IsValid())
		{
			SavedPlayerRot = PlayerActor->GetActorRotation();
			bPreCutscenePlayerInvBlock = PlayerActor->IsInventoryOpen();
			PlayerActor->SetInventoryOpen(true);
		}
		if (LeadWardenActor.IsValid()) { SavedWardenRot = LeadWardenActor->GetActorRotation(); }
		if (BossActor.IsValid()) { SavedBossRot = BossActor->GetActorRotation(); bBossRotationSaved = true; }
		bMovedActorsForStaging = true;
	}
	ActiveCutscene = CutsceneId;
	bDebugFrozen = true;
	CurrentShotIdx = ShotIndex;
	SetAllEnemiesCinematicPaused(true);

	const float ClampedT = FMath::Clamp(NormalizedTime, 0.0f, 1.0f);
	if (CutsceneId == EAshboundCutsceneId::Act1_CourtyardOath && PlayerActor.IsValid() && LeadWardenActor.IsValid())
	{
		const FVector ToW = (LeadWardenActor->GetActorLocation() - PlayerActor->GetActorLocation()).GetSafeNormal2D();
		if (!ToW.IsNearlyZero())
		{
			PlayerActor->SetActorRotation(ToW.Rotation());
			LeadWardenActor->SetActorRotation((-ToW).Rotation());
		}
	}
	else if (BossActor.IsValid() && PlayerActor.IsValid())
	{
		const FVector ToB = (BossActor->GetActorLocation() - PlayerActor->GetActorLocation()).GetSafeNormal2D();
		if (!ToB.IsNearlyZero())
		{
			PlayerActor->SetActorRotation(ToB.Rotation());
			BossActor->SetActorRotation((-ToB).Rotation());
		}
	}

	const FAshboundCineShot& Shot = ActiveShots[ShotIndex];
	if (ACharacter* SpkChar = Cast<ACharacter>(GetRoleActor(Shot.SpeakerRole)))
	{
		if (Shot.SpeakerRole != ECineActorRole::Boss || AshboundCineConst::HasFacialJawRig(SpkChar))
		{
			CaptureRestFaceForward(SpkChar);
		}
	}
	if (ForcedJawOpen >= 0.0f)
	{
		if (ACharacter* Spk = Cast<ACharacter>(GetRoleActor(Shot.SpeakerRole)))
		{
			const bool bCanPreviewFace = Shot.SpeakerRole != ECineActorRole::Boss
				|| AshboundCineConst::HasFacialJawRig(Spk);
			if (bCanPreviewFace)
			{
				if (UAshboundAnimInstance* AI = Cast<UAshboundAnimInstance>(Spk->GetMesh() ? Spk->GetMesh()->GetAnimInstance() : nullptr))
				{
					AI->SetManualFacePreview(true, FMath::Clamp(ForcedJawOpen, 0.0f, 1.0f), 0.35f, 0.0f);
				}
			}
		}
	}

	if (OwningPC.IsValid())
	{
		OwningPC->SetCinematicHUDHidden(true);
		OwningPC->SetViewTargetWithBlend(CineCamera, 0.0f);
	}
	if (CineWidget)
	{
		CineWidget->SetSubtitleOnlyMode(false);
		CineWidget->SetFadeAlpha(0.0f);
		CineWidget->SetLetterboxTarget(1.0f);
		CineWidget->TickAnimation(1.0f);
		CineWidget->SetShowSkipHint(true);
		CineWidget->SetSubtitle(Shot.SpeakerName, Shot.SubtitleText, Shot.bUseBossAccent);
		CineWidget->TickAnimation(1.0f);
	}
	UpdateShotCameraAndLighting(Shot, ClampedT);
}

void AAshboundCinematicDirector::DebugFreezePerformanceFrame(EAshboundCutsceneId CutsceneId, int32 ShotIndex, float SpeechTimeSec)
{
	DebugFreezeShot(CutsceneId, ShotIndex, 0.48f, -1.0f);
	if (!ActiveShots.IsValidIndex(ShotIndex))
	{
		return;
	}
	const FAshboundCineShot& Shot = ActiveShots[ShotIndex];
	if (const FFacePerformanceClip* Perf = PerformanceMap.Find(Shot.LineId))
	{
		if (ACharacter* Spk = Cast<ACharacter>(GetRoleActor(Shot.SpeakerRole)))
		{
			const bool bCanPreviewFace = Shot.SpeakerRole != ECineActorRole::Boss
				|| AshboundCineConst::HasFacialJawRig(Spk);
			if (bCanPreviewFace)
			{
				if (UAshboundAnimInstance* AI = Cast<UAshboundAnimInstance>(Spk->GetMesh() ? Spk->GetMesh()->GetAnimInstance() : nullptr))
				{
					AI->SetDebugPerformanceTime(*Perf, SpeechTimeSec);
				}
			}
		}
	}
	if (CineCamera)
	{
		UpdateSpeakerGazeToCamera(Shot, CineCamera->GetActorLocation(), true);
	}
}
