#include "UI/AshboundMenuWidget.h"
#include "AshboundCharacter.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"

namespace AshboundMenuUI
{
	static const FLinearColor DimBg(0.01f, 0.012f, 0.018f, 0.82f);
	static const FLinearColor PanelBg(0.042f, 0.039f, 0.037f, 0.98f);
	static const FLinearColor Gold(0.86f, 0.69f, 0.36f, 1.0f);
	static const FLinearColor DimGold(0.36f, 0.30f, 0.20f, 0.95f);
	static const FLinearColor Bone(0.95f, 0.92f, 0.86f, 1.0f);
	static const FLinearColor Muted(0.66f, 0.62f, 0.56f, 1.0f);
	static const FLinearColor BtnBg(0.18f, 0.145f, 0.10f, 1.0f);
	static const FLinearColor ActiveBtnBg(0.24f, 0.36f, 0.22f, 1.0f);
	static FSlateFontInfo Font(int32 Size, bool bBold = false) { return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size); }
}

void UAshboundMenuWidget::SetMenuMode(EAshboundMenuMode InMode)
{
	if (InMode == EAshboundMenuMode::Settings && CurrentMode != EAshboundMenuMode::Settings)
	{
		ReturnModeFromSettings = CurrentMode;
	}
	CurrentMode = InMode;
	if (ContentBox.IsValid())
	{
		RebuildContentBox();
	}
}

void UAshboundMenuWidget::SyncSettingsValues(float InMaster, float InSFX, float InAmb, float InMusic, int32 InPreset, float InSubtitleScale, bool bInReducedCameraShake)
{
	const bool bToggleChanged = (bReducedCameraShake != bInReducedCameraShake);
	MasterVol = FMath::Clamp(InMaster, 0.0f, 1.0f);
	SFXVol = FMath::Clamp(InSFX, 0.0f, 1.0f);
	AmbVol = FMath::Clamp(InAmb, 0.0f, 1.0f);
	MusicVol = FMath::Clamp(InMusic, 0.0f, 1.0f);
	GfxPreset = FMath::Clamp(InPreset, 0, 2);
	SubtitleScale = FMath::Clamp(InSubtitleScale, 0.8f, 1.5f);
	bReducedCameraShake = bInReducedCameraShake;
	if (bToggleChanged && ContentBox.IsValid())
	{
		RebuildContentBox();
	}
}

void UAshboundMenuWidget::AdjustSubtitleScale(float Delta)
{
	SubtitleScale = FMath::Clamp(FMath::RoundToFloat((SubtitleScale + Delta) * 10.0f) * 0.1f, 0.8f, 1.5f);
	OnSubtitleScaleChanged.ExecuteIfBound(SubtitleScale);
}

void UAshboundMenuWidget::SetBossDefeatedFlag(bool bDefeated)
{
	if (bBossDefeated != bDefeated)
	{
		bBossDefeated = bDefeated;
		if (ContentBox.IsValid())
		{
			RebuildContentBox();
		}
	}
}

float UAshboundMenuWidget::GetVolumeByChannel(int32 ChannelIdx) const
{
	switch (ChannelIdx)
	{
	case 0: return MasterVol;
	case 1: return SFXVol;
	case 2: return AmbVol;
	case 3: return MusicVol;
	default: return 1.0f;
	}
}

void UAshboundMenuWidget::AdjustVolumeByChannel(int32 ChannelIdx, float Delta)
{
	auto SnapTenth = [Delta](float Cur) -> float
	{
		return FMath::Clamp(FMath::RoundToInt((Cur + Delta) * 10.0f) * 0.1f, 0.0f, 1.0f);
	};
	switch (ChannelIdx)
	{
	case 0: MasterVol = SnapTenth(MasterVol); break;
	case 1: SFXVol = SnapTenth(SFXVol); break;
	case 2: AmbVol = SnapTenth(AmbVol); break;
	case 3: MusicVol = SnapTenth(MusicVol); break;
	default: return;
	}
	EmitAudio();
}

void UAshboundMenuWidget::EmitAudio()
{
	OnAudioChanged.ExecuteIfBound(MasterVol, SFXVol, AmbVol, MusicVol);
}

void UAshboundMenuWidget::AddActionButton(const FString& Label, FOnClicked Handler)
{
	ContentBox->AddSlot().AutoHeight().Padding(0.0f, 4.5f)
	[
		SNew(SBox).HeightOverride(38.0f)
		[
			SNew(SButton)
			.HAlign(HAlign_Center).VAlign(VAlign_Center)
			.ButtonColorAndOpacity(AshboundMenuUI::BtnBg)
			.OnClicked(Handler)
			[
				SNew(STextBlock)
				.Text(FText::FromString(Label))
				.Font(AshboundMenuUI::Font(11, true))
				.ColorAndOpacity(AshboundMenuUI::Bone)
			]
		]
	];
}

void UAshboundMenuWidget::AddVolumeRow(const FString& Label, int32 ChannelIdx)
{
	TWeakObjectPtr<UAshboundMenuWidget> WeakSelf(this);
	ContentBox->AddSlot().AutoHeight().Padding(0.0f, 5.0f)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(FText::FromString(Label)).Font(AshboundMenuUI::Font(11, true)).ColorAndOpacity(AshboundMenuUI::Bone)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(32.0f).HeightOverride(26.0f)
				[
					SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center)
					.ButtonColorAndOpacity(AshboundMenuUI::BtnBg)
					.OnClicked_Lambda([WeakSelf, ChannelIdx]()
					{
						if (UAshboundMenuWidget* Self = WeakSelf.Get())
						{
							Self->AdjustVolumeByChannel(ChannelIdx, -0.1f);
						}
						return FReply::Handled();
					})
					[ SNew(STextBlock).Text(FText::FromString(TEXT("-"))).Font(AshboundMenuUI::Font(13, true)).ColorAndOpacity(AshboundMenuUI::Bone) ]
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.0f, 0.0f)
			[
				SNew(SBox).WidthOverride(48.0f)
				[
					SNew(STextBlock)
					.Justification(ETextJustify::Center)
					.Text_Lambda([WeakSelf, ChannelIdx]()
					{
						const float V = WeakSelf.IsValid() ? WeakSelf->GetVolumeByChannel(ChannelIdx) : 0.0f;
						return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(V * 100.0f)));
					})
					.Font(AshboundMenuUI::Font(11, true))
					.ColorAndOpacity(AshboundMenuUI::Gold)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(32.0f).HeightOverride(26.0f)
				[
					SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center)
					.ButtonColorAndOpacity(AshboundMenuUI::BtnBg)
					.OnClicked_Lambda([WeakSelf, ChannelIdx]()
					{
						if (UAshboundMenuWidget* Self = WeakSelf.Get())
						{
							Self->AdjustVolumeByChannel(ChannelIdx, 0.1f);
						}
						return FReply::Handled();
					})
					[ SNew(STextBlock).Text(FText::FromString(TEXT("+"))).Font(AshboundMenuUI::Font(13, true)).ColorAndOpacity(AshboundMenuUI::Bone) ]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
		[
			SNew(SBox).HeightOverride(5.0f)
			[
				SNew(SProgressBar)
				.FillColorAndOpacity(AshboundMenuUI::Gold)
				.Percent_Lambda([WeakSelf, ChannelIdx]() -> TOptional<float>
				{
					return WeakSelf.IsValid() ? WeakSelf->GetVolumeByChannel(ChannelIdx) : 0.0f;
				})
			]
		]
	];
}

void UAshboundMenuWidget::RebuildContentBox()
{
	if (!ContentBox.IsValid())
	{
		return;
	}
	ContentBox->ClearChildren();
	TWeakObjectPtr<UAshboundMenuWidget> WeakSelf(this);

	FString Title = TEXT("ASHBOUND");
	FString Subtitle = bBossDefeated ? TEXT("Reaper Felled  |  Rematch Ready") : TEXT("Shadows of the Ruined Gate");
	if (CurrentMode == EAshboundMenuMode::Pause) { Title = TEXT("PAUSED"); Subtitle = TEXT("Take breath before the reckoning"); }
	else if (CurrentMode == EAshboundMenuMode::Grace) { Title = TEXT("SITE OF GRACE"); Subtitle = bBossDefeated ? TEXT("Sanctuary ember restored  |  Boss Felled") : TEXT("Sanctuary ember restored"); }
	else if (CurrentMode == EAshboundMenuMode::Settings) { Title = TEXT("SETTINGS"); Subtitle = TEXT("Audio & Graphics"); }

	ContentBox->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
	[
		SNew(STextBlock).Text(FText::FromString(Title)).Justification(ETextJustify::Center).Font(AshboundMenuUI::Font(24, true)).ColorAndOpacity(AshboundMenuUI::Gold)
	];
	ContentBox->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
	[
		SNew(STextBlock).Text(FText::FromString(Subtitle)).Justification(ETextJustify::Center).Font(AshboundMenuUI::Font(10)).ColorAndOpacity(AshboundMenuUI::Muted)
	];
	ContentBox->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
	[
		SNew(SSeparator).ColorAndOpacity(AshboundMenuUI::DimGold)
	];

	auto MakeSimpleClick = [WeakSelf](FOnSimpleAction UAshboundMenuWidget::* DelegatePtr) -> FOnClicked
	{
		return FOnClicked::CreateLambda([WeakSelf, DelegatePtr]()
		{
			if (UAshboundMenuWidget* Self = WeakSelf.Get())
			{
				(Self->*DelegatePtr).ExecuteIfBound();
			}
			return FReply::Handled();
		});
	};
	auto MakeModeClick = [WeakSelf](EAshboundMenuMode TargetMode) -> FOnClicked
	{
		return FOnClicked::CreateLambda([WeakSelf, TargetMode]()
		{
			if (UAshboundMenuWidget* Self = WeakSelf.Get())
			{
				Self->SetMenuMode(TargetMode);
			}
			return FReply::Handled();
		});
	};

	if (CurrentMode == EAshboundMenuMode::Title)
	{
		AddActionButton(TEXT("ENTER ASHBOUND"), MakeSimpleClick(&UAshboundMenuWidget::OnPlayOrResume));
		AddActionButton(TEXT("PILGRIM'S TRIAL  ·  TRAINING ROUTE"), MakeSimpleClick(&UAshboundMenuWidget::OnOpenPilgrimTrial));
		AddActionButton(TEXT("ASHBOUND ARENA"), MakeSimpleClick(&UAshboundMenuWidget::OnOpenAshboundArena));
		if (bBossDefeated)
		{
			AddActionButton(TEXT("REMATCH SEVAROG"), MakeSimpleClick(&UAshboundMenuWidget::OnRematchBoss));
		}
		AddActionButton(TEXT("SETTINGS"), MakeModeClick(EAshboundMenuMode::Settings));
		AddActionButton(TEXT("NEW GAME  (RESET PROGRESS)"), MakeSimpleClick(&UAshboundMenuWidget::OnNewGame));
		AddActionButton(TEXT("QUIT"), MakeSimpleClick(&UAshboundMenuWidget::OnQuitGame));
	}
	else if (CurrentMode == EAshboundMenuMode::Pause)
	{
		AddActionButton(TEXT("RESUME"), MakeSimpleClick(&UAshboundMenuWidget::OnPlayOrResume));
		AddActionButton(TEXT("PILGRIM'S TRIAL  ·  TRAINING ROUTE"), MakeSimpleClick(&UAshboundMenuWidget::OnOpenPilgrimTrial));
		AddActionButton(TEXT("ASHBOUND ARENA"), MakeSimpleClick(&UAshboundMenuWidget::OnOpenAshboundArena));
		AddActionButton(TEXT("EQUIPMENT  &  INVENTORY"), MakeSimpleClick(&UAshboundMenuWidget::OnOpenInventory));
		if (bBossDefeated)
		{
			AddActionButton(TEXT("REMATCH SEVAROG"), MakeSimpleClick(&UAshboundMenuWidget::OnRematchBoss));
		}
		AddActionButton(TEXT("SETTINGS"), MakeModeClick(EAshboundMenuMode::Settings));
		AddActionButton(TEXT("SAVE GAME"), MakeSimpleClick(&UAshboundMenuWidget::OnSaveGame));
		AddActionButton(TEXT("QUIT"), MakeSimpleClick(&UAshboundMenuWidget::OnQuitGame));
	}
	else if (CurrentMode == EAshboundMenuMode::Grace)
	{
		if (CachedGracePlayer.IsValid())
		{
			ContentBox->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
			[
				SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.09f, 0.078f, 0.066f, 0.96f)).Padding(FMargin(12.0f, 8.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Justification(ETextJustify::Center)
						.Text_Lambda([WeakSelf]()
						{
							const UAshboundMenuWidget* Self = WeakSelf.Get();
							const AAshboundCharacter* C = Self ? Self->CachedGracePlayer.Get() : nullptr;
							return C
								? FText::FromString(FString::Printf(TEXT("LVL %d   |   ASH: %d   |   NEXT COST: %d"), C->GetCharacterLevel(), C->GetAshRunes(), C->GetLevelUpCost()))
								: FText::GetEmpty();
						})
						.Font(AshboundMenuUI::Font(11, true))
						.ColorAndOpacity(AshboundMenuUI::Gold)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
					[
						SNew(STextBlock)
						.Justification(ETextJustify::Center)
						.Text_Lambda([WeakSelf]()
						{
							const UAshboundMenuWidget* Self = WeakSelf.Get();
							const AAshboundCharacter* C = Self ? Self->CachedGracePlayer.Get() : nullptr;
							return C
								? FText::FromString(FString::Printf(TEXT("VIG %d   |   END %d   |   STR %d"), C->GetVigorLevel(), C->GetEnduranceLevel(), C->GetStrengthLevel()))
								: FText::GetEmpty();
						})
						.Font(AshboundMenuUI::Font(10))
						.ColorAndOpacity(AshboundMenuUI::Muted)
					]
				]
			];
			auto AddStatBtn = [this, WeakSelf](const FString& Label, int32 StatIdx)
			{
				ContentBox->AddSlot().AutoHeight().Padding(0.0f, 3.0f)
				[
					SNew(SBox).HeightOverride(34.0f)
					[
						SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center)
						.IsEnabled_Lambda([WeakSelf, StatIdx]()
						{
							const UAshboundMenuWidget* Self = WeakSelf.Get();
							const AAshboundCharacter* C = Self ? Self->CachedGracePlayer.Get() : nullptr;
							if (!C || C->GetAshRunes() < C->GetLevelUpCost()) return false;
							const int32 CurLvl = (StatIdx == 0) ? C->GetVigorLevel() : ((StatIdx == 1) ? C->GetEnduranceLevel() : C->GetStrengthLevel());
							return CurLvl < 99;
						})
						.ButtonColorAndOpacity_Lambda([WeakSelf, StatIdx]()
						{
							const UAshboundMenuWidget* Self = WeakSelf.Get();
							const AAshboundCharacter* C = Self ? Self->CachedGracePlayer.Get() : nullptr;
							if (!C)
							{
								return FSlateColor(FLinearColor(0.11f, 0.10f, 0.09f, 1.0f));
							}
							const int32 CurLvl = (StatIdx == 0) ? C->GetVigorLevel() : ((StatIdx == 1) ? C->GetEnduranceLevel() : C->GetStrengthLevel());
							const bool bCanLevelUp = C->GetAshRunes() >= C->GetLevelUpCost() && CurLvl < 99;
							return FSlateColor(bCanLevelUp ? FLinearColor(0.24f, 0.32f, 0.16f, 1.0f) : FLinearColor(0.11f, 0.10f, 0.09f, 1.0f));
						})
						.OnClicked_Lambda([WeakSelf, StatIdx]()
						{
							if (UAshboundMenuWidget* Self = WeakSelf.Get())
							{
								if (AAshboundCharacter* C = Self->CachedGracePlayer.Get())
								{
									C->TryLevelUpStat(StatIdx);
								}
							}
							return FReply::Handled();
						})
						[ SNew(STextBlock).Text(FText::FromString(Label)).Font(AshboundMenuUI::Font(10, true)).ColorAndOpacity(AshboundMenuUI::Bone) ]
					]
				];
			};
			AddStatBtn(TEXT("LEVEL UP VIGOR  (+15 MAX HP)"), 0);
			AddStatBtn(TEXT("LEVEL UP ENDURANCE  (+12 STAM, +2.5/s REGEN)"), 1);
			AddStatBtn(TEXT("LEVEL UP STRENGTH  (+5% WEAPON DAMAGE)"), 2);
			ContentBox->AddSlot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 6.0f)[ SNew(SSeparator).ColorAndOpacity(AshboundMenuUI::DimGold) ];
		}
		AddActionButton(TEXT("REST  (REFILL FLASKS & RESET FOES)"), MakeSimpleClick(&UAshboundMenuWidget::OnRestAtGrace));
		if (bBossDefeated)
		{
			AddActionButton(TEXT("REMATCH SEVAROG"), MakeSimpleClick(&UAshboundMenuWidget::OnRematchBoss));
		}
		AddActionButton(TEXT("EQUIPMENT  &  INVENTORY"), MakeSimpleClick(&UAshboundMenuWidget::OnOpenInventory));
		AddActionButton(TEXT("SAVE GAME"), MakeSimpleClick(&UAshboundMenuWidget::OnSaveGame));
		AddActionButton(TEXT("LEAVE GRACE"), MakeSimpleClick(&UAshboundMenuWidget::OnPlayOrResume));
	}
	else if (CurrentMode == EAshboundMenuMode::Settings)
	{
		AddVolumeRow(TEXT("Master Volume"), 0);
		AddVolumeRow(TEXT("SFX Volume"), 1);
		AddVolumeRow(TEXT("Ambience Volume"), 2);
		AddVolumeRow(TEXT("Boss Music Volume"), 3);

		ContentBox->AddSlot().AutoHeight().Padding(0.0f, 14.0f, 0.0f, 6.0f)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("GRAPHICS PRESET"))).Font(AshboundMenuUI::Font(11, true)).ColorAndOpacity(AshboundMenuUI::Gold)
		];
		auto MakePresetBtn = [WeakSelf](const FString& Name, int32 Idx) -> TSharedRef<SWidget>
		{
			return SNew(SBox).HeightOverride(34.0f)
			[
				SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center)
				.ButtonColorAndOpacity_Lambda([WeakSelf, Idx]()
				{
					const int32 Cur = WeakSelf.IsValid() ? WeakSelf->GfxPreset : 1;
					return FSlateColor(Cur == Idx ? AshboundMenuUI::ActiveBtnBg : AshboundMenuUI::BtnBg);
				})
				.OnClicked_Lambda([WeakSelf, Idx]()
				{
					if (UAshboundMenuWidget* Self = WeakSelf.Get())
					{
						Self->GfxPreset = Idx;
						Self->OnGraphicsPresetChanged.ExecuteIfBound(Idx);
					}
					return FReply::Handled();
				})
				[ SNew(STextBlock).Text(FText::FromString(Name)).Font(AshboundMenuUI::Font(10, true)).ColorAndOpacity(AshboundMenuUI::Bone) ]
			];
		};
		ContentBox->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 4.0f, 0.0f)[ MakePresetBtn(TEXT("LOW"), 0) ]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(4.0f, 0.0f)[ MakePresetBtn(TEXT("MEDIUM"), 1) ]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(4.0f, 0.0f, 0.0f, 0.0f)[ MakePresetBtn(TEXT("HIGH"), 2) ]
		];
		ContentBox->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("SUBTITLE SIZE"))).Font(AshboundMenuUI::Font(11, true)).ColorAndOpacity(AshboundMenuUI::Gold)
		];
		ContentBox->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(52.0f).HeightOverride(34.0f)
				[
					SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center)
					.ButtonColorAndOpacity(AshboundMenuUI::BtnBg)
					.OnClicked_Lambda([WeakSelf]()
					{
						if (UAshboundMenuWidget* Self = WeakSelf.Get()) Self->AdjustSubtitleScale(-0.1f);
						return FReply::Handled();
					})
					[ SNew(STextBlock).Text(FText::FromString(TEXT("-"))).Font(AshboundMenuUI::Font(14, true)).ColorAndOpacity(AshboundMenuUI::Bone) ]
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Justification(ETextJustify::Center)
				.Text_Lambda([WeakSelf]()
				{
					const float Scale = WeakSelf.IsValid() ? WeakSelf->SubtitleScale : 1.0f;
					return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Scale * 100.0f)));
				})
				.Font(AshboundMenuUI::Font(11, true)).ColorAndOpacity(AshboundMenuUI::Bone)
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(52.0f).HeightOverride(34.0f)
				[
					SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center)
					.ButtonColorAndOpacity(AshboundMenuUI::BtnBg)
					.OnClicked_Lambda([WeakSelf]()
					{
						if (UAshboundMenuWidget* Self = WeakSelf.Get()) Self->AdjustSubtitleScale(0.1f);
						return FReply::Handled();
					})
					[ SNew(STextBlock).Text(FText::FromString(TEXT("+"))).Font(AshboundMenuUI::Font(14, true)).ColorAndOpacity(AshboundMenuUI::Bone) ]
				]
			]
		];
		AddActionButton(
			bReducedCameraShake ? TEXT("REDUCED CAMERA SHAKE: ON") : TEXT("REDUCED CAMERA SHAKE: OFF"),
			FOnClicked::CreateLambda([WeakSelf]()
			{
				if (UAshboundMenuWidget* Self = WeakSelf.Get())
				{
					Self->bReducedCameraShake = !Self->bReducedCameraShake;
					Self->OnReducedCameraShakeChanged.ExecuteIfBound(Self->bReducedCameraShake);
					Self->RebuildContentBox();
				}
				return FReply::Handled();
			}));
		AddActionButton(TEXT("BACK"), MakeModeClick(ReturnModeFromSettings));
	}
}

TSharedRef<SWidget> UAshboundMenuWidget::RebuildWidget()
{
	SetIsFocusable(true);
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	TSharedRef<SWidget> Out = SAssignNew(RootWidget, SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		[
			SNew(SBackgroundBlur).BlurStrength(14.0f)
			[
				SNew(SBorder).BorderImage(White).BorderBackgroundColor(AshboundMenuUI::DimBg)
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(470.0f)
			[
				SNew(SBorder).BorderImage(White).Padding(FMargin(2.0f)).BorderBackgroundColor(AshboundMenuUI::Gold)
				[
					SNew(SBorder).BorderImage(White).Padding(FMargin(28.0f, 24.0f)).BorderBackgroundColor(AshboundMenuUI::PanelBg)
					[
						SAssignNew(ContentBox, SVerticalBox)
					]
				]
			]
		];
	RebuildContentBox();
	return Out;
}

void UAshboundMenuWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	RootWidget.Reset();
	ContentBox.Reset();
}
