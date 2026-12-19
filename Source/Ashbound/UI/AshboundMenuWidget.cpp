#include "UI/AshboundMenuWidget.h"
#include "AshboundCharacter.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"

namespace AshboundMenuUI
{
	static const FLinearColor DimBg(0.01f, 0.012f, 0.018f, 0.78f);
	static const FLinearColor PanelBg(0.045f, 0.042f, 0.040f, 0.97f);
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

void UAshboundMenuWidget::SyncSettingsValues(float InMaster, float InSFX, float InAmb, float InMusic, int32 InPreset)
{
	MasterVol = FMath::Clamp(InMaster, 0.0f, 1.0f);
	SFXVol = FMath::Clamp(InSFX, 0.0f, 1.0f);
	AmbVol = FMath::Clamp(InAmb, 0.0f, 1.0f);
	MusicVol = FMath::Clamp(InMusic, 0.0f, 1.0f);
	GfxPreset = FMath::Clamp(InPreset, 0, 2);
}

void UAshboundMenuWidget::EmitAudio()
{
	OnAudioChanged.ExecuteIfBound(MasterVol, SFXVol, AmbVol, MusicVol);
}

void UAshboundMenuWidget::AddActionButton(const FString& Label, FOnClicked Handler)
{
	ContentBox->AddSlot().AutoHeight().Padding(0.0f, 5.0f)
	[
		SNew(SBox).HeightOverride(40.0f)
		[
			SNew(SButton)
			.HAlign(HAlign_Center).VAlign(VAlign_Center)
			.ButtonColorAndOpacity(AshboundMenuUI::BtnBg)
			.OnClicked(Handler)
			[
				SNew(STextBlock)
				.Text(FText::FromString(Label))
				.Font(AshboundMenuUI::Font(12, true))
				.ColorAndOpacity(AshboundMenuUI::Bone)
			]
		]
	];
}

void UAshboundMenuWidget::AddVolumeRow(const FString& Label, float* ValuePtr)
{
	ContentBox->AddSlot().AutoHeight().Padding(0.0f, 4.0f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Text(FText::FromString(Label)).Font(AshboundMenuUI::Font(11, true)).ColorAndOpacity(AshboundMenuUI::Bone)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(34.0f).HeightOverride(28.0f)
			[
				SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center)
				.ButtonColorAndOpacity(AshboundMenuUI::BtnBg)
				.OnClicked_Lambda([this, ValuePtr]()
				{
					*ValuePtr = FMath::Clamp(*ValuePtr - 0.1f, 0.0f, 1.0f);
					EmitAudio();
					return FReply::Handled();
				})
				[ SNew(STextBlock).Text(FText::FromString(TEXT("-"))).Font(AshboundMenuUI::Font(13, true)).ColorAndOpacity(AshboundMenuUI::Bone) ]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.0f, 0.0f)
		[
			SNew(SBox).WidthOverride(48.0f)
			[
				SNew(STextBlock)
				.Justification(ETextJustify::Center)
				.Text_Lambda([ValuePtr]() { return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt((*ValuePtr) * 100.0f))); })
				.Font(AshboundMenuUI::Font(11, true))
				.ColorAndOpacity(AshboundMenuUI::Gold)
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(34.0f).HeightOverride(28.0f)
			[
				SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center)
				.ButtonColorAndOpacity(AshboundMenuUI::BtnBg)
				.OnClicked_Lambda([this, ValuePtr]()
				{
					*ValuePtr = FMath::Clamp(*ValuePtr + 0.1f, 0.0f, 1.0f);
					EmitAudio();
					return FReply::Handled();
				})
				[ SNew(STextBlock).Text(FText::FromString(TEXT("+"))).Font(AshboundMenuUI::Font(13, true)).ColorAndOpacity(AshboundMenuUI::Bone) ]
			]
		]
	];
}

void UAshboundMenuWidget::RebuildContentBox()
{
	ContentBox->ClearChildren();

	FString Title = TEXT("ASHBOUND");
	FString Subtitle = TEXT("Shadows of the Ruined Gate");
	if (CurrentMode == EAshboundMenuMode::Pause) { Title = TEXT("PAUSED"); Subtitle = TEXT("Take breath before the reckoning"); }
	else if (CurrentMode == EAshboundMenuMode::Grace) { Title = TEXT("SITE OF GRACE"); Subtitle = TEXT("Sanctuary ember restored"); }
	else if (CurrentMode == EAshboundMenuMode::Settings) { Title = TEXT("SETTINGS"); Subtitle = TEXT("Audio & RTX 4050 Graphics"); }

	ContentBox->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
	[
		SNew(STextBlock).Text(FText::FromString(Title)).Justification(ETextJustify::Center).Font(AshboundMenuUI::Font(24, true)).ColorAndOpacity(AshboundMenuUI::Gold)
	];
	ContentBox->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
	[
		SNew(STextBlock).Text(FText::FromString(Subtitle)).Justification(ETextJustify::Center).Font(AshboundMenuUI::Font(10)).ColorAndOpacity(AshboundMenuUI::Muted)
	];
	ContentBox->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
	[
		SNew(SSeparator).ColorAndOpacity(AshboundMenuUI::DimGold)
	];

	if (CurrentMode == EAshboundMenuMode::Title)
	{
		AddActionButton(TEXT("ENTER ASHBOUND"), FOnClicked::CreateLambda([this]() { OnPlayOrResume.ExecuteIfBound(); return FReply::Handled(); }));
		AddActionButton(TEXT("SETTINGS"), FOnClicked::CreateLambda([this]() { SetMenuMode(EAshboundMenuMode::Settings); return FReply::Handled(); }));
		AddActionButton(TEXT("QUIT"), FOnClicked::CreateLambda([this]() { OnQuitGame.ExecuteIfBound(); return FReply::Handled(); }));
	}
	else if (CurrentMode == EAshboundMenuMode::Pause)
	{
		AddActionButton(TEXT("RESUME"), FOnClicked::CreateLambda([this]() { OnPlayOrResume.ExecuteIfBound(); return FReply::Handled(); }));
		AddActionButton(TEXT("EQUIPMENT  &  INVENTORY"), FOnClicked::CreateLambda([this]() { OnOpenInventory.ExecuteIfBound(); return FReply::Handled(); }));
		AddActionButton(TEXT("SETTINGS"), FOnClicked::CreateLambda([this]() { SetMenuMode(EAshboundMenuMode::Settings); return FReply::Handled(); }));
		AddActionButton(TEXT("SAVE GAME"), FOnClicked::CreateLambda([this]() { OnSaveGame.ExecuteIfBound(); return FReply::Handled(); }));
		AddActionButton(TEXT("QUIT"), FOnClicked::CreateLambda([this]() { OnQuitGame.ExecuteIfBound(); return FReply::Handled(); }));
	}
	else if (CurrentMode == EAshboundMenuMode::Grace)
	{
		if (AAshboundCharacter* P = CachedGracePlayer.Get())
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
						.Text_Lambda([this]()
						{
							const AAshboundCharacter* C = CachedGracePlayer.Get();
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
						.Text_Lambda([this]()
						{
							const AAshboundCharacter* C = CachedGracePlayer.Get();
							return C
								? FText::FromString(FString::Printf(TEXT("VIG %d   |   END %d   |   STR %d"), C->GetVigorLevel(), C->GetEnduranceLevel(), C->GetStrengthLevel()))
								: FText::GetEmpty();
						})
						.Font(AshboundMenuUI::Font(10))
						.ColorAndOpacity(AshboundMenuUI::Muted)
					]
				]
			];
			auto AddStatBtn = [this](const FString& Label, int32 StatIdx)
			{
				ContentBox->AddSlot().AutoHeight().Padding(0.0f, 3.0f)
				[
					SNew(SBox).HeightOverride(34.0f)
					[
						SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center)
						.ButtonColorAndOpacity_Lambda([this]()
						{
							const AAshboundCharacter* C = CachedGracePlayer.Get();
							const bool bCanAfford = C && C->GetAshRunes() >= C->GetLevelUpCost();
							return FSlateColor(bCanAfford ? FLinearColor(0.24f, 0.32f, 0.16f, 1.0f) : FLinearColor(0.11f, 0.10f, 0.09f, 1.0f));
						})
						.OnClicked_Lambda([this, StatIdx]()
						{
							if (AAshboundCharacter* C = CachedGracePlayer.Get())
							{
								C->TryLevelUpStat(StatIdx);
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
		AddActionButton(TEXT("REST  (REFILL FLASKS & RESET FOES)"), FOnClicked::CreateLambda([this]() { OnRestAtGrace.ExecuteIfBound(); return FReply::Handled(); }));
		AddActionButton(TEXT("EQUIPMENT  &  INVENTORY"), FOnClicked::CreateLambda([this]() { OnOpenInventory.ExecuteIfBound(); return FReply::Handled(); }));
		AddActionButton(TEXT("SAVE GAME"), FOnClicked::CreateLambda([this]() { OnSaveGame.ExecuteIfBound(); return FReply::Handled(); }));
		AddActionButton(TEXT("LEAVE GRACE"), FOnClicked::CreateLambda([this]() { OnPlayOrResume.ExecuteIfBound(); return FReply::Handled(); }));
	}
	else if (CurrentMode == EAshboundMenuMode::Settings)
	{
		AddVolumeRow(TEXT("Master Volume"), &MasterVol);
		AddVolumeRow(TEXT("SFX Volume"), &SFXVol);
		AddVolumeRow(TEXT("Ambience Volume"), &AmbVol);
		AddVolumeRow(TEXT("Boss Music Volume"), &MusicVol);

		ContentBox->AddSlot().AutoHeight().Padding(0.0f, 14.0f, 0.0f, 6.0f)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("GRAPHICS PRESET"))).Font(AshboundMenuUI::Font(11, true)).ColorAndOpacity(AshboundMenuUI::Gold)
		];
		auto MakePresetBtn = [this](const FString& Name, int32 Idx) -> TSharedRef<SWidget>
		{
			return SNew(SBox).HeightOverride(34.0f)
			[
				SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center)
				.ButtonColorAndOpacity_Lambda([this, Idx]() { return FSlateColor(GfxPreset == Idx ? AshboundMenuUI::ActiveBtnBg : AshboundMenuUI::BtnBg); })
				.OnClicked_Lambda([this, Idx]()
				{
					GfxPreset = Idx;
					OnGraphicsPresetChanged.ExecuteIfBound(Idx);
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
		AddActionButton(TEXT("BACK"), FOnClicked::CreateLambda([this]() { SetMenuMode(ReturnModeFromSettings); return FReply::Handled(); }));
	}
}

TSharedRef<SWidget> UAshboundMenuWidget::RebuildWidget()
{
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	TSharedRef<SWidget> Out = SAssignNew(RootWidget, SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		[
			SNew(SBackgroundBlur).BlurStrength(10.0f)
			[
				SNew(SBorder).BorderImage(White).BorderBackgroundColor(AshboundMenuUI::DimBg)
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(460.0f)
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
