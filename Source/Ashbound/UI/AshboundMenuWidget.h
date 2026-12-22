#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AshboundMenuWidget.generated.h"

UENUM(BlueprintType)
enum class EAshboundMenuMode : uint8
{
	Title,
	Pause,
	Grace,
	Settings
};

class AAshboundCharacter;

/**
 * Pure-C++ blurred dark-fantasy menu widget for Title screen, Pause menu, Site of Grace menu,
 * and Settings (Master/SFX/Ambience/Music volume + Low/Medium/High graphics presets).
 */
UCLASS()
class ASHBOUND_API UAshboundMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetMenuMode(EAshboundMenuMode InMode);
	EAshboundMenuMode GetCurrentMode() const { return CurrentMode; }
	void ReturnFromSettings() { SetMenuMode(ReturnModeFromSettings); }
	void SyncSettingsValues(float InMaster, float InSFX, float InAmb, float InMusic, int32 InPreset, float InSubtitleScale, bool bInReducedCameraShake);
	void SetBossDefeatedFlag(bool bDefeated);
	void BindPlayerForGrace(AAshboundCharacter* InPlayer) { CachedGracePlayer = InPlayer; }

	DECLARE_DELEGATE(FOnSimpleAction);
	DECLARE_DELEGATE_FourParams(FOnAudioChanged, float, float, float, float);
	DECLARE_DELEGATE_OneParam(FOnGraphicsPresetChanged, int32);
	DECLARE_DELEGATE_OneParam(FOnSubtitleScaleChanged, float);
	DECLARE_DELEGATE_OneParam(FOnReducedCameraShakeChanged, bool);

	FOnSimpleAction OnPlayOrResume;
	FOnSimpleAction OnOpenInventory;
	FOnSimpleAction OnRestAtGrace;
	FOnSimpleAction OnRematchBoss;
	FOnSimpleAction OnNewGame;
	FOnSimpleAction OnOpenPilgrimTrial;
	FOnSimpleAction OnOpenAshboundArena;
	FOnSimpleAction OnSaveGame;
	FOnSimpleAction OnQuitGame;
	FOnAudioChanged OnAudioChanged;
	FOnGraphicsPresetChanged OnGraphicsPresetChanged;
	FOnSubtitleScaleChanged OnSubtitleScaleChanged;
	FOnReducedCameraShakeChanged OnReducedCameraShakeChanged;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	EAshboundMenuMode CurrentMode = EAshboundMenuMode::Title;
	EAshboundMenuMode ReturnModeFromSettings = EAshboundMenuMode::Pause;
	float MasterVol = 1.0f;
	float SFXVol = 1.0f;
	float AmbVol = 0.70f;
	float MusicVol = 0.65f;
	int32 GfxPreset = 1;
	float SubtitleScale = 1.0f;
	bool bReducedCameraShake = false;
	bool bBossDefeated = false;

	TSharedPtr<class SWidget> RootWidget;
	TSharedPtr<class SVerticalBox> ContentBox;
	TWeakObjectPtr<AAshboundCharacter> CachedGracePlayer;

	void RebuildContentBox();
	void AddActionButton(const FString& Label, FOnClicked Handler);
	void AddVolumeRow(const FString& Label, int32 ChannelIdx);
	float GetVolumeByChannel(int32 ChannelIdx) const;
	void AdjustVolumeByChannel(int32 ChannelIdx, float Delta);
	void EmitAudio();
	void AdjustSubtitleScale(float Delta);
};
