#include "Cinematic/AshboundCinematicWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

namespace AshboundCineStyle
{
	static const FLinearColor GoldAccent(0.84f, 0.67f, 0.34f, 1.0f);
	static const FLinearColor EmeraldAccent(0.32f, 0.88f, 0.56f, 1.0f);
	static const FLinearColor BoneSub(0.96f, 0.93f, 0.86f, 1.0f);
	static const FLinearColor SkipMuted(0.84f, 0.78f, 0.68f, 0.76f);
	static const FLinearColor BlackBar(0.0f, 0.0f, 0.0f, 1.0f);
	static const float MaxBarHeightSlate = 138.0f; // True 2.39:1 scope framing on 1920x1080!
}

TSharedRef<SWidget> UAshboundCinematicWidget::RebuildWidget()
{
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");

	TSharedRef<SWidget> Out = SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SAssignNew(FadeBorder, SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f))
			.Padding(0.0f)
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Top)
		[
			SAssignNew(TopBarBox, SBox)
			.HeightOverride(0.0f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(AshboundCineStyle::BlackBar)
				.Padding(0.0f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					.HAlign(HAlign_Right)
					.VAlign(VAlign_Center)
					.Padding(FMargin(0.0f, 0.0f, 36.0f, 0.0f))
					[
						SAssignNew(SkipHintWidget, SBorder)
						.BorderImage(WhiteBrush)
						.BorderBackgroundColor(FLinearColor(0.08f, 0.07f, 0.06f, 0.58f))
						.Padding(FMargin(12.0f, 5.0f))
						.Visibility(EVisibility::Collapsed)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("SPACE / ESC   SKIP")))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
							.ColorAndOpacity(FSlateColor(AshboundCineStyle::SkipMuted))
						]
					]
				]
			]
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Bottom)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Bottom)
			[
				SAssignNew(BottomBarBox, SBox)
				.HeightOverride(0.0f)
				[
					SNew(SBorder)
					.BorderImage(WhiteBrush)
					.BorderBackgroundColor(AshboundCineStyle::BlackBar)
					.Padding(0.0f)
				]
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Bottom)
			.Padding(FMargin(48.0f, 0.0f, 48.0f, 16.0f))
			[
				SAssignNew(SubtitleContainer, SVerticalBox)
				.Visibility(EVisibility::Collapsed)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(FMargin(0.0f, 0.0f, 0.0f, 5.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(FMargin(0.0f, 0.0f, 12.0f, 0.0f))
					[
						SNew(SBox)
						.WidthOverride(34.0f)
						.HeightOverride(1.5f)
						[
							SAssignNew(SpeakerRuleL, SBorder)
							.BorderImage(WhiteBrush)
							.BorderBackgroundColor(AshboundCineStyle::GoldAccent)
						]
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						SAssignNew(SpeakerText, STextBlock)
						.Text(FText::GetEmpty())
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
						.ColorAndOpacity(FSlateColor(AshboundCineStyle::GoldAccent))
						.ShadowOffset(FVector2D(1.5f, 1.5f))
						.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.92f))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(FMargin(12.0f, 0.0f, 0.0f, 0.0f))
					[
						SNew(SBox)
						.WidthOverride(34.0f)
						.HeightOverride(1.5f)
						[
							SAssignNew(SpeakerRuleR, SBorder)
							.BorderImage(WhiteBrush)
							.BorderBackgroundColor(AshboundCineStyle::GoldAccent)
						]
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SAssignNew(SubtitleText, STextBlock)
					.Text(FText::GetEmpty())
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", FMath::RoundToInt(17.0f * SubtitleScale)))
					.Justification(ETextJustify::Center)
					.WrapTextAt(900.0f)
					.ColorAndOpacity(FSlateColor(AshboundCineStyle::BoneSub))
					.ShadowOffset(FVector2D(1.8f, 1.8f))
					.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.95f))
				]
			]
		];
	if (SpeakerText.IsValid() && !ActiveSpeaker.IsEmpty())
	{
		SpeakerText->SetText(FText::FromString(ActiveSpeaker.ToString().ToUpper()));
	}
	if (SubtitleText.IsValid() && !ActiveLine.IsEmpty())
	{
		SubtitleText->SetText(ActiveLine);
	}
	ApplyVisualState();
	return Out;
}

void UAshboundCinematicWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	FadeBorder.Reset();
	TopBarBox.Reset();
	BottomBarBox.Reset();
	SubtitleContainer.Reset();
	SpeakerRuleL.Reset();
	SpeakerRuleR.Reset();
	SpeakerText.Reset();
	SubtitleText.Reset();
	SkipHintWidget.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UAshboundCinematicWidget::SetLetterboxTarget(float Alpha01)
{
	TargetLetterbox = FMath::Clamp(Alpha01, 0.0f, 1.0f);
}

void UAshboundCinematicWidget::SetFadeAlpha(float Alpha01)
{
	CurrentFade = FMath::Clamp(Alpha01, 0.0f, 1.0f);
	ApplyVisualState();
}

void UAshboundCinematicWidget::SetSubtitle(const FText& SpeakerName, const FText& LineText, bool bIsBossSpeaker)
{
	ActiveSpeaker = SpeakerName;
	ActiveLine = LineText;
	bBossAccent = bIsBossSpeaker;
	TargetSubtitleOpacity = LineText.IsEmpty() ? 0.0f : 1.0f;
	if (SpeakerText.IsValid())
	{
		SpeakerText->SetText(FText::FromString(SpeakerName.ToString().ToUpper()));
	}
	if (SubtitleText.IsValid())
	{
		SubtitleText->SetText(LineText);
	}
	ApplyVisualState();
}

void UAshboundCinematicWidget::SetSubtitleScale(float Scale)
{
	SubtitleScale = FMath::Clamp(Scale, 0.8f, 1.5f);
	if (SubtitleText.IsValid())
	{
		SubtitleText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", FMath::RoundToInt(17.0f * SubtitleScale)));
	}
}

void UAshboundCinematicWidget::ClearSubtitle()
{
	TargetSubtitleOpacity = 0.0f;
	ApplyVisualState();
}

void UAshboundCinematicWidget::SetShowSkipHint(bool bShow)
{
	bSkipVisible = bShow;
	ApplyVisualState();
}

void UAshboundCinematicWidget::SetSubtitleOnlyMode(bool bSubOnly)
{
	bSubtitleOnly = bSubOnly;
	if (bSubOnly)
	{
		TargetLetterbox = 0.0f;
		CurrentLetterbox = 0.0f;
		bSkipVisible = false;
	}
	ApplyVisualState();
}

void UAshboundCinematicWidget::TickAnimation(float RealDelta)
{
	const float Dt = FMath::Clamp(RealDelta, 0.0f, 0.1f);
	CurrentLetterbox = FMath::FInterpTo(CurrentLetterbox, bSubtitleOnly ? 0.0f : TargetLetterbox, Dt, 6.5f);
	if (FMath::IsNearlyEqual(CurrentLetterbox, bSubtitleOnly ? 0.0f : TargetLetterbox, 0.004f))
	{
		CurrentLetterbox = bSubtitleOnly ? 0.0f : TargetLetterbox;
	}
	SubtitleOpacity = FMath::FInterpTo(SubtitleOpacity, TargetSubtitleOpacity, Dt, TargetSubtitleOpacity > SubtitleOpacity ? 10.0f : 7.0f);
	if (FMath::IsNearlyEqual(SubtitleOpacity, TargetSubtitleOpacity, 0.005f))
	{
		SubtitleOpacity = TargetSubtitleOpacity;
	}
	ApplyVisualState();
}

void UAshboundCinematicWidget::ApplyVisualState()
{
	// True responsive 2.39:1 scope bars computed from actual live viewport size (fits 720p, 1080p, 1440p & PIE pane!).
	float TargetBarH = AshboundCineStyle::MaxBarHeightSlate;
	const FVector2D LocalSz = GetCachedGeometry().GetLocalSize();
	if (LocalSz.X > 100.0f && LocalSz.Y > 100.0f)
	{
		const float ScopePictureH = LocalSz.X / 2.39f;
		TargetBarH = FMath::Clamp((LocalSz.Y - ScopePictureH) * 0.5f, 52.0f, 190.0f);
	}
	const float BarH = bSubtitleOnly ? 0.0f : (TargetBarH * CurrentLetterbox);
	if (TopBarBox.IsValid())
	{
		TopBarBox->SetHeightOverride(BarH);
	}
	if (BottomBarBox.IsValid())
	{
		BottomBarBox->SetHeightOverride(BarH);
	}
	if (FadeBorder.IsValid())
	{
		FadeBorder->SetBorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, CurrentFade));
	}
	if (SkipHintWidget.IsValid())
	{
		SkipHintWidget->SetVisibility((bSkipVisible && !bSubtitleOnly && CurrentLetterbox > 0.35f) ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
	}
	if (SubtitleContainer.IsValid())
	{
		SubtitleContainer->SetVisibility(SubtitleOpacity > 0.02f ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
	}
	FLinearColor Accent = bBossAccent ? AshboundCineStyle::EmeraldAccent : AshboundCineStyle::GoldAccent;
	Accent.A *= SubtitleOpacity;
	FLinearColor SubCol = AshboundCineStyle::BoneSub;
	SubCol.A *= SubtitleOpacity;
	if (SpeakerRuleL.IsValid()) { SpeakerRuleL->SetBorderBackgroundColor(Accent); }
	if (SpeakerRuleR.IsValid()) { SpeakerRuleR->SetBorderBackgroundColor(Accent); }
	if (SpeakerText.IsValid())
	{
		SpeakerText->SetColorAndOpacity(FSlateColor(Accent));
		SpeakerText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.92f * SubtitleOpacity));
	}
	if (SubtitleText.IsValid())
	{
		SubtitleText->SetColorAndOpacity(FSlateColor(SubCol));
		SubtitleText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.95f * SubtitleOpacity));
	}
}
