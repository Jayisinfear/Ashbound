#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/AshboundCombatTypes.h"
#include "World/AshboundRelicTypes.h"
#include "AshboundHUDWidget.generated.h"

class UProgressBar;
class UTextBlock;
class UWidget;
class UBorder;
class UImage;
class USizeBox;
class UTexture2D;
class AAshboundCharacter;
class ABossArenaGate;
class UProstheticComponent;

/**
 * C++ HUD base class rendering an ornate, non-overlapping Elden Ring-style HUD
 * (top-left Level + framed HP/Stamina, top-center Boss/Target bar, bottom-left 84x84 quick-slots,
 * bottom-right Ash counter) while collapsing legacy flat WBP bars cleanly.
 */
UCLASS(Abstract)
class ASHBOUND_API UAshboundHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "HUD|Cinematic")
	void SetCinematicMode(bool bActive);

	void SetJourneyGuide(const FText& Heading, const FText& Body, bool bVisible);
	void SetWorldNotice(const FText& Heading, const FText& Body, bool bVisible);

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

protected:
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> PlayerHealthBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> PlayerPostureBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> GourdCountText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> EmblemCountText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> TargetHealthBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> TargetPostureBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TargetDeathblowPipsText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BossNameplateText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LockOnReticle;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> GrappleIndicatorText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> VictoryBannerText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ControlsLegendText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> PerilousKanjiBanner;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> DeathblowPrompt;

private:
	TWeakObjectPtr<AAshboundCharacter> CachedPlayer;
	TWeakObjectPtr<UProstheticComponent> CachedProsthetic;
	TWeakObjectPtr<ABossArenaGate> CachedArenaGate;
	TWeakObjectPtr<AActor> BoundBossActor;
	TWeakObjectPtr<AActor> LastTargetActor;
	TWeakObjectPtr<AActor> ParryCueAttacker;

	// Programmatic ornate HUD elements
	UPROPERTY(Transient) TObjectPtr<UBorder> ScreenFadeOverlay;
	UPROPERTY(Transient) TObjectPtr<UWidget> VitalsClusterRoot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LevelCrestText;
	UPROPERTY(Transient) TObjectPtr<USizeBox> OrnateHPSizeBox;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> OrnateHPTrailBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> OrnateHPBar;
	UPROPERTY(Transient) TObjectPtr<USizeBox> OrnateStamSizeBox;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> OrnateStamTrailBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> OrnateStamBar;

	UPROPERTY(Transient) TObjectPtr<UWidget> TargetClusterRoot;
	UPROPERTY(Transient) TObjectPtr<USizeBox> OrnateTargetHPSizeBox;
	UPROPERTY(Transient) TObjectPtr<USizeBox> OrnateTargetPostSizeBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OrnateTargetNameText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OrnateTargetPipsText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OrnateTargetDamageText;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> OrnateTargetHPTrailBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> OrnateTargetHPBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> OrnateTargetPostureBar;

	// Pooled world-space mini HP/stance bars for damaged non-locked enemies
	UPROPERTY(Transient) TArray<TObjectPtr<UWidget>> MiniBarRoots;
	UPROPERTY(Transient) TArray<TObjectPtr<UProgressBar>> MiniBarHP;
	UPROPERTY(Transient) TArray<TObjectPtr<UProgressBar>> MiniBarPosture;

	UPROPERTY(Transient) TObjectPtr<UWidget> QuickSlotsRoot;
	UPROPERTY(Transient) TObjectPtr<UImage> ActiveWeaponIconImg;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ActiveWeaponNameText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> QuickFlaskCountText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> QuickToolNameText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> QuickToolCountText;

	UPROPERTY(Transient) TObjectPtr<UWidget> AshClusterRoot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> AshCounterText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> AshGainPopupText;
	UPROPERTY(Transient) TObjectPtr<UBorder> JourneyGuideRoot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> JourneyGuideHeading;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> JourneyGuideBody;
	UPROPERTY(Transient) TObjectPtr<UBorder> WorldNoticeRoot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> WorldNoticeHeading;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> WorldNoticeBody;
	UPROPERTY(Transient) TObjectPtr<UBorder> RelicBadgeRoot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RelicBadgeText;

	UPROPERTY(Transient) TObjectPtr<UTexture2D> IconSwordTex;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> IconHammerTex;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> IconAxeTex;

	EPlayerWeaponType LastShownWeapon = EPlayerWeaponType::Sword;
	bool bWeaponIconDirty = true;
	int32 LastAshShown = -1;
	int32 LastLevelShown = -1;
	int32 LastFlaskShown = -1;
	int32 LastToolCountShown = -1;
	EProstheticType LastToolTypeShown = EProstheticType::LoadedShuriken;
	bool bToolTextDirty = true;
	bool bPlayerTrailInitialized = false;
	bool bLastStaminaMode = true;
	bool bDestroyed = false;
	bool bCinematicHidden = false;
	bool bJourneyGuideVisible = false;
	bool bWorldNoticeVisible = false;
	EAshboundRelic LastRelicShown = EAshboundRelic::None;
	bool bRelicShownInitialized = false;

	float PlayerTrailPercent = 1.0f;
	float PlayerStamTrailPercent = 1.0f;
	float TargetTrailPercent = 1.0f;
	float LastTargetHealth = -1.0f;
	float ComboDamageTally = 0.0f;
	double ComboDamageFadeEndTime = 0.0;
	float ScreenFadeAlpha = 0.0f;
	float MiniBarLoSAccumulator = 0.0f;
	TMap<TWeakObjectPtr<class AAshboundEnemy>, bool> MiniBarLoSCache;
	double PerilousHideWorldTime = 0.0;
	double ParryCueStartWorldTime = 0.0;
	double ParryCueEndWorldTime = 0.0;
	double VictoryHideWorldTime = 0.0;
	bool bParryCueActive = false;
	FString BaseIncomingLabel;

	void BuildOrnateHUD(class UCanvasPanel* RootCanvas);
	void CacheAndBindPlayer();
	void ResetRuntimeCaches();
	void ResetTransientPointers();

	UFUNCTION()
	void HandlePerilousTelegraph(EPerilousType PerilousType, AActor* SourceActor);

	UFUNCTION()
	void HandleIncomingAttackTelegraph(AActor* Attacker, FName AttackId, EPerilousType PerilousType, float StartupSec);

	UFUNCTION()
	void HandleBossDefeated(AActor* DeadBoss);
};
