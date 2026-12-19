#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/AshboundCombatTypes.h"
#include "AshboundHUDWidget.generated.h"

class UProgressBar;
class UTextBlock;
class UWidget;
class AAshboundCharacter;
class ABossArenaGate;

/**
 * C++ HUD base class with BindWidgetOptional slots for Player/Boss HP, Posture, Gourd, Emblems, and Perilous alerts.
 */
UCLASS(Abstract)
class ASHBOUND_API UAshboundHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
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
	TWeakObjectPtr<ABossArenaGate> CachedArenaGate;
	TWeakObjectPtr<AActor> BoundBossActor;
	TWeakObjectPtr<AActor> ParryCueAttacker;
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> PlayerDamageTrailBar;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> TargetDamageTrailBar;

	UPROPERTY(Transient)
	TObjectPtr<class UBorder> ScreenFadeOverlay;

	UPROPERTY(Transient)
	TObjectPtr<class UImage> ActiveWeaponIconImg;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> QuickFlaskCountText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> QuickToolNameText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> QuickToolCountText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> AshCounterText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> AshGainPopupText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CompactHintText;

	UPROPERTY(Transient)
	TObjectPtr<class UTexture2D> IconSwordTex;

	UPROPERTY(Transient)
	TObjectPtr<class UTexture2D> IconHammerTex;

	UPROPERTY(Transient)
	TObjectPtr<class UTexture2D> IconAxeTex;

	EPlayerWeaponType LastShownWeapon = EPlayerWeaponType::Sword;
	bool bWeaponIconDirty = true;

	float PlayerTrailPercent = 1.0f;
	float TargetTrailPercent = 1.0f;
	float ScreenFadeAlpha = 0.0f;
	double PerilousHideWorldTime = 0.0;
	double ParryCueStartWorldTime = 0.0;
	double ParryCueEndWorldTime = 0.0;
	double VictoryHideWorldTime = 0.0;
	bool bParryCueActive = false;
	FString BaseIncomingLabel;

	void CacheAndBindPlayer();

	UFUNCTION()
	void HandlePerilousTelegraph(EPerilousType PerilousType, AActor* SourceActor);

	UFUNCTION()
	void HandleIncomingAttackTelegraph(AActor* Attacker, FName AttackId, EPerilousType PerilousType, float StartupSec);

	UFUNCTION()
	void HandleBossDefeated(AActor* DeadBoss);
};
