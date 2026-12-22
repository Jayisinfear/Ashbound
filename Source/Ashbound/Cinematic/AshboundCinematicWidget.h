#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AshboundCinematicWidget.generated.h"

/**
 * Pure-C++ cinema overlay rendering smooth 2.39:1 letterbox bars, burnished-gold speaker nameplate,
 * crisp shadowed subtitles, fade curtain, and subtle [SPACE / ESC] SKIP prompt.
 * Supports full-cutscene mode and lightweight subtitle-only mode for in-fight boss lines.
 */
UCLASS()
class ASHBOUND_API UAshboundCinematicWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetLetterboxTarget(float Alpha01);
	void SetFadeAlpha(float Alpha01);
	void SetSubtitle(const FText& SpeakerName, const FText& LineText, bool bIsBossSpeaker);
	void SetSubtitleScale(float Scale);
	void ClearSubtitle();
	void SetShowSkipHint(bool bShow);
	void SetSubtitleOnlyMode(bool bSubOnly);
	void TickAnimation(float RealDelta);

	float GetCurrentLetterboxAlpha() const { return CurrentLetterbox; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	float TargetLetterbox = 0.0f;
	float CurrentLetterbox = 0.0f;
	float CurrentFade = 0.0f;
	float SubtitleOpacity = 0.0f;
	float TargetSubtitleOpacity = 0.0f;
	bool bSkipVisible = false;
	bool bSubtitleOnly = false;
	bool bBossAccent = false;
	float SubtitleScale = 1.0f;

	FText ActiveSpeaker;
	FText ActiveLine;

	TSharedPtr<class SBorder> FadeBorder;
	TSharedPtr<class SBox> TopBarBox;
	TSharedPtr<class SBox> BottomBarBox;
	TSharedPtr<class SWidget> SubtitleContainer;
	TSharedPtr<class SBorder> SpeakerRuleL;
	TSharedPtr<class SBorder> SpeakerRuleR;
	TSharedPtr<class STextBlock> SpeakerText;
	TSharedPtr<class STextBlock> SubtitleText;
	TSharedPtr<class SWidget> SkipHintWidget;

	void ApplyVisualState();
};
