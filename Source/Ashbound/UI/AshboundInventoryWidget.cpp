#include "UI/AshboundInventoryWidget.h"
#include "AshboundCharacter.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"

namespace AshboundInvStyle
{
	static const FLinearColor Backdrop(0.02f, 0.02f, 0.03f, 0.72f);
	static const FLinearColor PanelFill(0.055f, 0.050f, 0.048f, 0.96f);
	static const FLinearColor SlotFill(0.085f, 0.078f, 0.070f, 0.95f);
	static const FLinearColor SlotLockedFill(0.045f, 0.045f, 0.048f, 0.78f);
	static const FLinearColor Gold(0.84f, 0.68f, 0.36f, 1.0f);
	static const FLinearColor DimGold(0.42f, 0.35f, 0.22f, 0.90f);
	static const FLinearColor BoneText(0.93f, 0.90f, 0.84f, 1.0f);
	static const FLinearColor MutedText(0.62f, 0.59f, 0.54f, 1.0f);
	static const FLinearColor EquippedBtn(0.24f, 0.36f, 0.20f, 1.0f);
	static const FLinearColor ActionBtn(0.26f, 0.21f, 0.14f, 1.0f);

	static FSlateFontInfo SerifFont(int32 Size, bool bBold = false)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	}
}

void UAshboundInventoryWidget::RefreshFromCharacter(AAshboundCharacter* PlayerChar)
{
	CachedPlayer = PlayerChar;
	DisplayedWeapon = PlayerChar ? PlayerChar->GetEquippedWeapon() : EPlayerWeaponType::Sword;
}

TSharedRef<SWidget> UAshboundInventoryWidget::RebuildWidget()
{
	if (CachedPlayer.IsValid())
	{
		DisplayedWeapon = CachedPlayer->GetEquippedWeapon();
	}

	const auto MakeWeaponCard = [this](EPlayerWeaponType Weapon, const FString& Name, const FString& Archetype, const FString& StatLine, const FString& Desc, bool bIsSword) -> TSharedRef<SWidget>
	{
		return SNew(SBorder)
			.Padding(FMargin(2.0f))
			.BorderBackgroundColor_Lambda([this, Weapon]() { return GetCardBorderColor(Weapon); })
			[
				SNew(SBorder)
				.Padding(FMargin(16.0f, 14.0f))
				.BorderBackgroundColor(AshboundInvStyle::SlotFill)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(STextBlock)
								.Text(FText::FromString(Name))
								.Font(AshboundInvStyle::SerifFont(15, true))
								.ColorAndOpacity(AshboundInvStyle::BoneText)
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
							[
								SNew(STextBlock)
								.Text(FText::FromString(Archetype))
								.Font(AshboundInvStyle::SerifFont(10, false))
								.ColorAndOpacity(AshboundInvStyle::Gold)
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.0f, 0.0f, 0.0f, 0.0f)
						[
							SNew(SBox).MinDesiredWidth(112.0f).HeightOverride(34.0f)
							[
								SNew(SButton)
								.HAlign(HAlign_Center)
								.VAlign(VAlign_Center)
								.ButtonColorAndOpacity_Lambda([this, Weapon]() { return GetButtonFillColor(Weapon); })
								.OnClicked(FOnClicked::CreateUObject(this, bIsSword ? &UAshboundInventoryWidget::HandleEquipSword : &UAshboundInventoryWidget::HandleEquipHammer))
								[
									SNew(STextBlock)
									.Text_Lambda([this, bIsSword]() { return bIsSword ? GetSwordButtonLabel() : GetHammerButtonLabel(); })
									.Font(AshboundInvStyle::SerifFont(10, true))
									.ColorAndOpacity(AshboundInvStyle::BoneText)
								]
							]
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 6.0f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(StatLine))
						.Font(AshboundInvStyle::SerifFont(10, true))
						.ColorAndOpacity(AshboundInvStyle::BoneText)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Text(FText::FromString(Desc))
						.AutoWrapText(true)
						.Font(AshboundInvStyle::SerifFont(10, false))
						.ColorAndOpacity(AshboundInvStyle::MutedText)
					]
				]
			];
	};

	const TSharedRef<SWidget> Content =
		SAssignNew(RootOverlay, SBorder)
		.Padding(FMargin(0.0f))
		.BorderBackgroundColor(AshboundInvStyle::Backdrop)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(860.0f)
			[
				// Outer gold hairline frame
				SNew(SBorder)
				.Padding(FMargin(2.0f))
				.BorderBackgroundColor(AshboundInvStyle::Gold)
				[
					SNew(SBorder)
					.Padding(FMargin(28.0f, 24.0f))
					.BorderBackgroundColor(AshboundInvStyle::PanelFill)
					[
						SNew(SVerticalBox)

						// Header
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Text(FText::FromString(TEXT("EQUIPMENT  &  INVENTORY")))
								.Font(AshboundInvStyle::SerifFont(20, true))
								.ColorAndOpacity(AshboundInvStyle::Gold)
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(SBox).MinDesiredWidth(88.0f).HeightOverride(32.0f)
								[
									SNew(SButton)
									.HAlign(HAlign_Center)
									.VAlign(VAlign_Center)
									.ButtonColorAndOpacity(AshboundInvStyle::ActionBtn)
									.OnClicked(FOnClicked::CreateUObject(this, &UAshboundInventoryWidget::HandleCloseClicked))
									[
										SNew(STextBlock)
										.Text(FText::FromString(TEXT("CLOSE")))
										.Font(AshboundInvStyle::SerifFont(10, true))
										.ColorAndOpacity(AshboundInvStyle::BoneText)
									]
								]
							]
						]

						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 18.0f)
						[
							SNew(SSeparator)
							.ColorAndOpacity(AshboundInvStyle::DimGold)
						]

						// Main 2-column grid
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)

							// Left column: Active Loadout Slots (Weapon + Reserved Armor Slot)
							+ SHorizontalBox::Slot().FillWidth(0.39f).Padding(0.0f, 0.0f, 18.0f, 0.0f)
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
								[
									SNew(STextBlock)
									.Text(FText::FromString(TEXT("EQUIPPED SLOTS")))
									.Font(AshboundInvStyle::SerifFont(11, true))
									.ColorAndOpacity(AshboundInvStyle::Gold)
								]

								// Right-Hand Weapon Slot
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
								[
									SNew(SBorder)
									.Padding(FMargin(1.5f))
									.BorderBackgroundColor(AshboundInvStyle::Gold)
									[
										SNew(SBorder)
										.Padding(FMargin(14.0f, 12.0f))
										.BorderBackgroundColor(AshboundInvStyle::SlotFill)
										[
											SNew(SVerticalBox)
											+ SVerticalBox::Slot().AutoHeight()
											[
												SNew(STextBlock)
												.Text(FText::FromString(TEXT("RIGHT-HAND WEAPON")))
												.Font(AshboundInvStyle::SerifFont(9, true))
												.ColorAndOpacity(AshboundInvStyle::MutedText)
											]
											+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 4.0f)
											[
												SNew(STextBlock)
												.Text_Lambda([this]() { return GetActiveWeaponTitle(); })
												.Font(AshboundInvStyle::SerifFont(14, true))
												.ColorAndOpacity(AshboundInvStyle::BoneText)
											]
											+ SVerticalBox::Slot().AutoHeight()
											[
												SNew(STextBlock)
												.Text_Lambda([this]() { return GetActiveWeaponStats(); })
												.AutoWrapText(true)
												.Font(AshboundInvStyle::SerifFont(10, false))
												.ColorAndOpacity(AshboundInvStyle::Gold)
											]
										]
									]
								]

								// Armor Slot (intentionally unwired placeholder)
								+ SVerticalBox::Slot().AutoHeight()
								[
									SNew(SBorder)
									.Padding(FMargin(1.0f))
									.BorderBackgroundColor(AshboundInvStyle::DimGold)
									[
										SNew(SBorder)
										.Padding(FMargin(14.0f, 12.0f))
										.BorderBackgroundColor(AshboundInvStyle::SlotLockedFill)
										[
											SNew(SVerticalBox)
											+ SVerticalBox::Slot().AutoHeight()
											[
												SNew(STextBlock)
												.Text(FText::FromString(TEXT("ARMOR")))
												.Font(AshboundInvStyle::SerifFont(9, true))
												.ColorAndOpacity(AshboundInvStyle::MutedText)
											]
											+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 3.0f)
											[
												SNew(STextBlock)
												.Text(FText::FromString(TEXT("EMPTY SLOT")))
												.Font(AshboundInvStyle::SerifFont(13, true))
												.ColorAndOpacity(AshboundInvStyle::MutedText)
											]
											+ SVerticalBox::Slot().AutoHeight()
											[
												SNew(STextBlock)
												.Text(FText::FromString(TEXT("Reserved for armor sets (coming soon). No defense bonus wired yet.")))
												.AutoWrapText(true)
												.Font(AshboundInvStyle::SerifFont(9, false))
												.ColorAndOpacity(AshboundInvStyle::MutedText)
											]
										]
									]
								]
							]

							// Right column: Weapon Arsenal
							+ SHorizontalBox::Slot().FillWidth(0.61f)
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
								[
									SNew(STextBlock)
									.Text(FText::FromString(TEXT("ARMAMENTS  (SELECT TO EQUIP)")))
									.Font(AshboundInvStyle::SerifFont(11, true))
									.ColorAndOpacity(AshboundInvStyle::Gold)
								]
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
								[
									MakeWeaponCard(
										EPlayerWeaponType::Sword,
										TEXT("GREYSTONE'S BLADE"),
										TEXT("Longsword  |  Slash / Balanced"),
										TEXT("DMG  1.00x   |   STANCE  1.00x   |   SPD  1.00x   |   STAM  1.00x"),
										TEXT("Forged knight's broadsword. Swift four-hit light chains and crisp charged thrust for punishing openings."),
										true)
								]
								+ SVerticalBox::Slot().AutoHeight()
								[
									MakeWeaponCard(
										EPlayerWeaponType::WarHammer,
										TEXT("IRON WAR HAMMER"),
										TEXT("Great Hammer  |  Strike / Posture Breaker"),
										TEXT("DMG  1.55x   |   STANCE  1.95x   |   SPD  0.76x   |   STAM  1.45x"),
										TEXT("Heavy flanged iron warhammer. Slower, stamina-hungry swings that shatter enemy stance and stagger hard."),
										false)
								]
							]
						]

						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 18.0f, 0.0f, 0.0f)
						[
							SNew(SSeparator)
							.ColorAndOpacity(AshboundInvStyle::DimGold)
						]

						// Footer
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("Press [I] or [Esc] to return to combat.")))
							.Justification(ETextJustify::Center)
							.Font(AshboundInvStyle::SerifFont(10, false))
							.ColorAndOpacity(AshboundInvStyle::MutedText)
						]
					]
				]
			]
		];

	return Content;
}

void UAshboundInventoryWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	RootOverlay.Reset();
}

EPlayerWeaponType UAshboundInventoryWidget::GetDisplayedWeapon() const
{
	if (CachedPlayer.IsValid())
	{
		return CachedPlayer->GetEquippedWeapon();
	}
	return DisplayedWeapon;
}

FReply UAshboundInventoryWidget::HandleEquipSword()
{
	if (!CachedPlayer.IsValid())
	{
		return FReply::Handled();
	}
	CachedPlayer->EquipWeapon(EPlayerWeaponType::Sword, /*bPlayAudio=*/true);
	DisplayedWeapon = CachedPlayer->GetEquippedWeapon();
	return FReply::Handled();
}

FReply UAshboundInventoryWidget::HandleEquipHammer()
{
	if (!CachedPlayer.IsValid())
	{
		return FReply::Handled();
	}
	CachedPlayer->EquipWeapon(EPlayerWeaponType::WarHammer, /*bPlayAudio=*/true);
	DisplayedWeapon = CachedPlayer->GetEquippedWeapon();
	return FReply::Handled();
}

FReply UAshboundInventoryWidget::HandleCloseClicked()
{
	OnCloseRequested.ExecuteIfBound();
	return FReply::Handled();
}

FText UAshboundInventoryWidget::GetActiveWeaponTitle() const
{
	return (GetDisplayedWeapon() == EPlayerWeaponType::WarHammer)
		? FText::FromString(TEXT("Iron War Hammer"))
		: FText::FromString(TEXT("Greystone's Blade"));
}

FText UAshboundInventoryWidget::GetActiveWeaponStats() const
{
	return (GetDisplayedWeapon() == EPlayerWeaponType::WarHammer)
		? FText::FromString(TEXT("DMG 1.55x  |  Stance 1.95x  |  Heavy Swing"))
		: FText::FromString(TEXT("DMG 1.00x  |  Stance 1.00x  |  Fast Swing"));
}

FText UAshboundInventoryWidget::GetSwordButtonLabel() const
{
	return (GetDisplayedWeapon() == EPlayerWeaponType::Sword)
		? FText::FromString(TEXT("EQUIPPED"))
		: FText::FromString(TEXT("EQUIP"));
}

FText UAshboundInventoryWidget::GetHammerButtonLabel() const
{
	return (GetDisplayedWeapon() == EPlayerWeaponType::WarHammer)
		? FText::FromString(TEXT("EQUIPPED"))
		: FText::FromString(TEXT("EQUIP"));
}

FSlateColor UAshboundInventoryWidget::GetCardBorderColor(EPlayerWeaponType Weapon) const
{
	return FSlateColor(IsWeaponEquipped(Weapon) ? AshboundInvStyle::Gold : AshboundInvStyle::DimGold);
}

FSlateColor UAshboundInventoryWidget::GetButtonFillColor(EPlayerWeaponType Weapon) const
{
	return FSlateColor(IsWeaponEquipped(Weapon) ? AshboundInvStyle::EquippedBtn : AshboundInvStyle::ActionBtn);
}
