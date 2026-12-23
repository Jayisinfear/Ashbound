#include "UI/AshboundInventoryWidget.h"
#include "AshboundCharacter.h"
#include "AshboundPlayerController.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"

namespace AshboundInvUI
{
	static const FLinearColor DimOverlay(0.01f, 0.012f, 0.018f, 0.84f);
	static const FLinearColor PanelBg(0.045f, 0.042f, 0.040f, 0.98f);
	static const FLinearColor CardBg(0.085f, 0.078f, 0.070f, 0.98f);
	static const FLinearColor Gold(0.86f, 0.69f, 0.36f, 1.0f);
	static const FLinearColor DimGold(0.36f, 0.30f, 0.20f, 0.95f);
	static const FLinearColor Bone(0.95f, 0.92f, 0.86f, 1.0f);
	static const FLinearColor Muted(0.68f, 0.64f, 0.58f, 1.0f);
	static const FLinearColor BtnEquip(0.28f, 0.22f, 0.14f, 1.0f);
	static const FLinearColor BtnActive(0.20f, 0.38f, 0.22f, 1.0f);

	static FSlateFontInfo Font(int32 Size, bool bBold = false)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	}

	static FString WeaponName(EPlayerWeaponType W)
	{
		switch (W)
		{
		case EPlayerWeaponType::WarHammer: return TEXT("Iron War Hammer");
		case EPlayerWeaponType::BattleAxe: return TEXT("Executioner's Axe");
		default: return TEXT("Greystone's Blade");
		}
	}

	static FString ArmorName(EPlayerArmorType A)
	{
		switch (A)
		{
		case EPlayerArmorType::Dragonlord: return TEXT("Dragonlord Plate");
		case EPlayerArmorType::Novaborn:   return TEXT("Novaborn Armor");
		case EPlayerArmorType::WhiteTiger: return TEXT("White Tiger Furs");
		default: return TEXT("Knight Plate");
		}
	}
}

void UAshboundInventoryWidget::EnsureIconsLoaded()
{
	if (!SwordBrush.IsValid()) { SwordBrush = MakeShared<FSlateBrush>(); }
	if (!HammerBrush.IsValid()) { HammerBrush = MakeShared<FSlateBrush>(); }
	if (!AxeBrush.IsValid()) { AxeBrush = MakeShared<FSlateBrush>(); }
	if (!ArmorBrush.IsValid()) { ArmorBrush = MakeShared<FSlateBrush>(); }
	if (bIconsLoaded)
	{
		return;
	}
	bool bAllLoaded = true;
	auto LoadIcon = [this, &bAllLoaded](const TCHAR* Path, TSharedPtr<FSlateBrush>& OutBrush)
	{
		if (UTexture2D* Tex = Cast<UTexture2D>(FSoftObjectPath(Path).TryLoad()))
		{
			LoadedIconTextures.AddUnique(Tex);
			OutBrush->SetResourceObject(Tex);
			OutBrush->ImageSize = FVector2D(56.0f, 56.0f);
			OutBrush->DrawAs = ESlateBrushDrawType::Image;
		}
		else
		{
			OutBrush->DrawAs = ESlateBrushDrawType::NoDrawType;
			bAllLoaded = false;
		}
	};
	LoadIcon(TEXT("/Game/Ashbound/UI/Icons/T_Icon_Sword.T_Icon_Sword"), SwordBrush);
	LoadIcon(TEXT("/Game/Ashbound/UI/Icons/T_Icon_WarHammer.T_Icon_WarHammer"), HammerBrush);
	LoadIcon(TEXT("/Game/Ashbound/UI/Icons/T_Icon_Axe.T_Icon_Axe"), AxeBrush);
	LoadIcon(TEXT("/Game/Ashbound/UI/Icons/T_Icon_Armor.T_Icon_Armor"), ArmorBrush);
	bIconsLoaded = bAllLoaded;
}

const FSlateBrush* UAshboundInventoryWidget::GetBrushForWeapon(EPlayerWeaponType W) const
{
	switch (W)
	{
	case EPlayerWeaponType::WarHammer: return HammerBrush.Get();
	case EPlayerWeaponType::BattleAxe: return AxeBrush.Get();
	default: return SwordBrush.Get();
	}
}

void UAshboundInventoryWidget::RefreshFromCharacter(AAshboundCharacter* PlayerChar)
{
	CachedPlayer = PlayerChar;
	if (PlayerChar)
	{
		CachedWeapon = PlayerChar->GetEquippedWeapon();
		CachedArmor = PlayerChar->GetEquippedArmor();
	}
	else
	{
		CachedWeapon = EPlayerWeaponType::Sword;
		CachedArmor = EPlayerArmorType::KnightPlate;
	}
}

EPlayerWeaponType UAshboundInventoryWidget::GetDisplayedWeapon() const
{
	return CachedPlayer.IsValid() ? CachedPlayer->GetEquippedWeapon() : CachedWeapon;
}

EPlayerArmorType UAshboundInventoryWidget::GetDisplayedArmor() const
{
	return CachedPlayer.IsValid() ? CachedPlayer->GetEquippedArmor() : CachedArmor;
}

TSharedRef<SWidget> UAshboundInventoryWidget::RebuildWidget()
{
	SetIsFocusable(true);
	EnsureIconsLoaded();
	const FSlateBrush* SolidWhite = FCoreStyle::Get().GetBrush("WhiteBrush");
	TWeakObjectPtr<UAshboundInventoryWidget> WeakSelf(this);

	const auto MakeWeaponCard = [WeakSelf, SolidWhite](EPlayerWeaponType W, const FString& Name, const FString& Role, const FString& Stats) -> TSharedRef<SWidget>
	{
		const FSlateBrush* IconBrush = WeakSelf.IsValid() ? WeakSelf->GetBrushForWeapon(W) : nullptr;
		return SNew(SBorder)
			.BorderImage(SolidWhite)
			.Padding(FMargin(1.5f))
			.BorderBackgroundColor_Lambda([WeakSelf, W]()
			{
				const bool bEq = WeakSelf.IsValid() && WeakSelf->GetDisplayedWeapon() == W;
				return FSlateColor(bEq ? AshboundInvUI::Gold : AshboundInvUI::DimGold);
			})
			[
				SNew(SBorder)
				.BorderImage(SolidWhite)
				.Padding(FMargin(12.0f, 10.0f))
				.BorderBackgroundColor(AshboundInvUI::CardBg)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 12.0f, 0.0f)
					[
						SNew(SBox).WidthOverride(52.0f).HeightOverride(52.0f)
						[
							SNew(SBorder).BorderImage(SolidWhite).BorderBackgroundColor(FLinearColor(0.03f, 0.028f, 0.026f, 1.0f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
							[
								SNew(SImage).Image(IconBrush)
							]
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text(FText::FromString(Name)).Font(AshboundInvUI::Font(13, true)).ColorAndOpacity(AshboundInvUI::Bone) ]
						+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text(FText::FromString(Role)).Font(AshboundInvUI::Font(9)).ColorAndOpacity(AshboundInvUI::Gold) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)[ SNew(STextBlock).Text(FText::FromString(Stats)).Font(AshboundInvUI::Font(9, true)).ColorAndOpacity(AshboundInvUI::Muted) ]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.0f, 0.0f, 0.0f, 0.0f)
					[
						SNew(SBox).MinDesiredWidth(96.0f).HeightOverride(30.0f)
						[
							SNew(SButton)
							.HAlign(HAlign_Center).VAlign(VAlign_Center)
							.ButtonColorAndOpacity_Lambda([WeakSelf, W]()
							{
								const bool bEq = WeakSelf.IsValid() && WeakSelf->GetDisplayedWeapon() == W;
								return FSlateColor(bEq ? AshboundInvUI::BtnActive : AshboundInvUI::BtnEquip);
							})
							.OnClicked_Lambda([WeakSelf, W]() { return WeakSelf.IsValid() ? WeakSelf->HandleEquipWeapon(W) : FReply::Handled(); })
							[
								SNew(STextBlock)
								.Text_Lambda([WeakSelf, W]() { return FText::FromString((WeakSelf.IsValid() && WeakSelf->GetDisplayedWeapon() == W) ? TEXT("EQUIPPED") : TEXT("EQUIP")); })
								.Font(AshboundInvUI::Font(9, true))
								.ColorAndOpacity(AshboundInvUI::Bone)
							]
						]
					]
				]
			];
	};

	const auto MakeArmorCard = [WeakSelf, SolidWhite](EPlayerArmorType A, const FString& Name, const FString& Stats) -> TSharedRef<SWidget>
	{
		const FSlateBrush* ArmorIconPtr = WeakSelf.IsValid() ? WeakSelf->ArmorBrush.Get() : nullptr;
		return SNew(SBorder)
			.BorderImage(SolidWhite)
			.Padding(FMargin(1.5f))
			.BorderBackgroundColor_Lambda([WeakSelf, A]()
			{
				const bool bEq = WeakSelf.IsValid() && WeakSelf->GetDisplayedArmor() == A;
				return FSlateColor(bEq ? AshboundInvUI::Gold : AshboundInvUI::DimGold);
			})
			[
				SNew(SBorder)
				.BorderImage(SolidWhite)
				.Padding(FMargin(12.0f, 9.0f))
				.BorderBackgroundColor(AshboundInvUI::CardBg)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)
					[
						SNew(SBox).WidthOverride(38.0f).HeightOverride(38.0f)
						[
							SNew(SImage).Image(ArmorIconPtr)
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text(FText::FromString(Name)).Font(AshboundInvUI::Font(12, true)).ColorAndOpacity(AshboundInvUI::Bone) ]
						+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text(FText::FromString(Stats)).Font(AshboundInvUI::Font(9)).ColorAndOpacity(AshboundInvUI::Muted) ]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f, 0.0f, 0.0f)
					[
						SNew(SBox).MinDesiredWidth(88.0f).HeightOverride(28.0f)
						[
							SNew(SButton)
							.HAlign(HAlign_Center).VAlign(VAlign_Center)
							.ButtonColorAndOpacity_Lambda([WeakSelf, A]()
							{
								const bool bEq = WeakSelf.IsValid() && WeakSelf->GetDisplayedArmor() == A;
								return FSlateColor(bEq ? AshboundInvUI::BtnActive : AshboundInvUI::BtnEquip);
							})
							.OnClicked_Lambda([WeakSelf, A]() { return WeakSelf.IsValid() ? WeakSelf->HandleEquipArmor(A) : FReply::Handled(); })
							[
								SNew(STextBlock)
								.Text_Lambda([WeakSelf, A]() { return FText::FromString((WeakSelf.IsValid() && WeakSelf->GetDisplayedArmor() == A) ? TEXT("WORN") : TEXT("WEAR")); })
								.Font(AshboundInvUI::Font(9, true))
								.ColorAndOpacity(AshboundInvUI::Bone)
							]
						]
					]
				]
			];
	};

	TWeakObjectPtr<AAshboundPlayerController> RelicOwner = Cast<AAshboundPlayerController>(GetOwningPlayer());
	TSharedRef<SHorizontalBox> RelicRow = SNew(SHorizontalBox);
	struct FRelicChoice { EAshboundRelic Id; const TCHAR* Name; const TCHAR* ShortStat; const TCHAR* Description; };
	const FRelicChoice Relics[] = {
		{EAshboundRelic::None, TEXT("UNEQUIP"), TEXT("Clear slot"), TEXT("Remove the equipped relic")},
		{EAshboundRelic::RootSeed, TEXT("ROOT SEED"), TEXT("+20 Max HP"), TEXT("Grove guardian relic  |  +20 maximum health")},
		{EAshboundRelic::EmberSeal, TEXT("EMBER SEAL"), TEXT("+18 Max Stamina"), TEXT("Foundry guardian relic  |  +18 maximum stamina")},
		{EAshboundRelic::HollowLens, TEXT("HOLLOW LENS"), TEXT("+15% Stam Regen"), TEXT("Citadel guardian relic  |  +15% stamina regeneration")}
	};
	for (const FRelicChoice& Choice : Relics)
	{
		const EAshboundRelic Id = Choice.Id;
		RelicRow->AddSlot().FillWidth(1.f).Padding(3.f, 2.f)
		[
			SNew(SBorder)
			.BorderImage(SolidWhite)
			.Padding(FMargin(1.5f))
			.BorderBackgroundColor_Lambda([RelicOwner, Id]()
			{
				const bool bEq = RelicOwner.IsValid() && RelicOwner->GetEquippedWorldRelic() == Id && Id != EAshboundRelic::None;
				return FSlateColor(bEq ? AshboundInvUI::Gold : AshboundInvUI::DimGold);
			})
			[
				SNew(SButton)
				.IsEnabled_Lambda([RelicOwner, Id]()
				{
					return RelicOwner.IsValid() && (Id == EAshboundRelic::None ||
						(RelicOwner->GetWorldRelicMask() & AshboundRelicBit(Id)) != 0);
				})
				.ButtonColorAndOpacity_Lambda([RelicOwner, Id]()
				{
					return FSlateColor(RelicOwner.IsValid() && RelicOwner->GetEquippedWorldRelic() == Id
						? AshboundInvUI::BtnActive : AshboundInvUI::BtnEquip);
				})
				.ContentPadding(FMargin(8.f, 6.f))
				.ToolTipText(FText::FromString(Choice.Description))
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				.OnClicked_Lambda([WeakSelf, RelicOwner, Id]()
				{
					if (RelicOwner.IsValid() && RelicOwner->EquipWorldRelic(Id))
					{
						if (WeakSelf.IsValid())
						{
							WeakSelf->OnEquipmentChanged.ExecuteIfBound();
						}
					}
					return FReply::Handled();
				})
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock).Text(FText::FromString(Choice.Name))
						.Font(AshboundInvUI::Font(10, true)).ColorAndOpacity(AshboundInvUI::Bone)
						.Justification(ETextJustify::Center)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f, 0.f, 0.f)
					[
						SNew(STextBlock).Text(FText::FromString(Choice.ShortStat))
						.Font(AshboundInvUI::Font(8, false)).ColorAndOpacity(AshboundInvUI::Gold)
						.Justification(ETextJustify::Center)
					]
				]
			]
		];
	}

	TSharedRef<SWidget> Content = SAssignNew(RootOverlay, SOverlay)
		// Real screen blur so busy cobblestone/lantern backgrounds never merge into text!
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		[
			SNew(SBackgroundBlur)
			.BlurStrength(14.0f)
			[
				SNew(SBorder)
				.BorderImage(SolidWhite)
				.BorderBackgroundColor(AshboundInvUI::DimOverlay)
			]
		]
		// Centered solid obsidian Equipment panel
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(1020.0f)
			[
				SNew(SBorder)
				.BorderImage(SolidWhite)
				.Padding(FMargin(2.0f))
				.BorderBackgroundColor(AshboundInvUI::Gold)
				[
					SNew(SBorder)
					.BorderImage(SolidWhite)
					.Padding(FMargin(26.0f, 22.0f))
					.BorderBackgroundColor(AshboundInvUI::PanelBg)
					[
						SNew(SVerticalBox)
						// Header
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 10.0f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight()
								[
									SNew(STextBlock)
									.Text(FText::FromString(TEXT("EQUIPMENT  &  INVENTORY")))
									.Font(AshboundInvUI::Font(20, true))
									.ColorAndOpacity(AshboundInvUI::Gold)
								]
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
								[
									SNew(STextBlock)
									.Text_Lambda([WeakSelf]()
									{
										const UAshboundInventoryWidget* Self = WeakSelf.Get();
										const AAshboundCharacter* P = Self ? Self->CachedPlayer.Get() : nullptr;
										if (!P) return FText::GetEmpty();
										return FText::FromString(FString::Printf(TEXT("LVL %d   |   ASH %d   |   VIG %d   |   END %d   |   STR %d  (+%d%% DMG)"),
											P->GetCharacterLevel(), P->GetAshRunes(), P->GetVigorLevel(), P->GetEnduranceLevel(), P->GetStrengthLevel(), (P->GetStrengthLevel() - 1) * 5));
									})
									.Font(AshboundInvUI::Font(10, true))
									.ColorAndOpacity(AshboundInvUI::Muted)
								]
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(SBox).MinDesiredWidth(92.0f).HeightOverride(32.0f)
								[
									SNew(SButton)
									.HAlign(HAlign_Center).VAlign(VAlign_Center)
									.ButtonColorAndOpacity(AshboundInvUI::BtnEquip)
									.OnClicked(FOnClicked::CreateUObject(this, &UAshboundInventoryWidget::HandleCloseClicked))
									[
										SNew(STextBlock).Text(FText::FromString(TEXT("CLOSE"))).Font(AshboundInvUI::Font(10, true)).ColorAndOpacity(AshboundInvUI::Bone)
									]
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
						[
							SNew(SSeparator).ColorAndOpacity(AshboundInvUI::DimGold)
						]
						// Active Loadout Strip
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 16.0f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(0.5f).Padding(0.0f, 0.0f, 10.0f, 0.0f)
							[
								SNew(SBorder).BorderImage(SolidWhite).Padding(FMargin(12.0f, 8.0f)).BorderBackgroundColor(AshboundInvUI::CardBg)
								[
									SNew(SVerticalBox)
									+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text(FText::FromString(TEXT("ACTIVE WEAPON"))).Font(AshboundInvUI::Font(9, true)).ColorAndOpacity(AshboundInvUI::Gold) ]
									+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text_Lambda([WeakSelf]() { return WeakSelf.IsValid() ? WeakSelf->GetActiveWeaponTitle() : FText::GetEmpty(); }).Font(AshboundInvUI::Font(13, true)).ColorAndOpacity(AshboundInvUI::Bone) ]
									+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text_Lambda([WeakSelf]() { return WeakSelf.IsValid() ? WeakSelf->GetActiveWeaponStats() : FText::GetEmpty(); }).Font(AshboundInvUI::Font(9)).ColorAndOpacity(AshboundInvUI::Muted) ]
								]
							]
							+ SHorizontalBox::Slot().FillWidth(0.5f).Padding(10.0f, 0.0f, 0.0f, 0.0f)
							[
								SNew(SBorder).BorderImage(SolidWhite).Padding(FMargin(12.0f, 8.0f)).BorderBackgroundColor(AshboundInvUI::CardBg)
								[
									SNew(SVerticalBox)
									+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text(FText::FromString(TEXT("ACTIVE ARMOR"))).Font(AshboundInvUI::Font(9, true)).ColorAndOpacity(AshboundInvUI::Gold) ]
									+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text_Lambda([WeakSelf]() { return WeakSelf.IsValid() ? WeakSelf->GetActiveArmorTitle() : FText::GetEmpty(); }).Font(AshboundInvUI::Font(13, true)).ColorAndOpacity(AshboundInvUI::Bone) ]
									+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text_Lambda([WeakSelf]() { return WeakSelf.IsValid() ? WeakSelf->GetActiveArmorStats() : FText::GetEmpty(); }).Font(AshboundInvUI::Font(9)).ColorAndOpacity(AshboundInvUI::Muted) ]
								]
							]
						]
						// 2 Columns: Weapons | Armor Sets
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(0.54f).Padding(0.0f, 0.0f, 16.0f, 0.0f)
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)[ SNew(STextBlock).Text(FText::FromString(TEXT("ARMAMENTS"))).Font(AshboundInvUI::Font(11, true)).ColorAndOpacity(AshboundInvUI::Gold) ]
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)[ MakeWeaponCard(EPlayerWeaponType::Sword, TEXT("Greystone's Blade"), TEXT("Longsword  |  Fast & Balanced"), TEXT("DMG 0.85x | Stance 0.90x | SPD 1.00x | STA 1.00x")) ]
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)[ MakeWeaponCard(EPlayerWeaponType::WarHammer, TEXT("Iron War Hammer"), TEXT("Great Hammer  |  Heavy Native Slam Moveset"), TEXT("DMG 1.20x | Stance 1.45x | SPD 0.86x | STA 1.38x")) ]
								+ SVerticalBox::Slot().AutoHeight()[ MakeWeaponCard(EPlayerWeaponType::BattleAxe, TEXT("Executioner's Axe"), TEXT("Battle Axe  |  Unique Native Cleave Moveset"), TEXT("DMG 1.05x | Stance 1.15x | SPD 0.90x | STA 1.20x")) ]
							]
							+ SHorizontalBox::Slot().FillWidth(0.46f)
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)[ SNew(STextBlock).Text(FText::FromString(TEXT("ARMOR SETS (LIVE MESH SWAP)"))).Font(AshboundInvUI::Font(11, true)).ColorAndOpacity(AshboundInvUI::Gold) ]
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 7.0f)[ MakeArmorCard(EPlayerArmorType::KnightPlate, TEXT("Knight Plate"), TEXT("DEF 100% | HP +0 | Roll 1.00x")) ]
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 7.0f)[ MakeArmorCard(EPlayerArmorType::Dragonlord, TEXT("Dragonlord Plate"), TEXT("DEF +28% | HP +35 | Stance +25% | Heavy")) ]
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 7.0f)[ MakeArmorCard(EPlayerArmorType::Novaborn, TEXT("Novaborn Armor"), TEXT("DEF -8% | HP +10 | Roll 1.14x | Stam +25%")) ]
								+ SVerticalBox::Slot().AutoHeight()[ MakeArmorCard(EPlayerArmorType::WhiteTiger, TEXT("White Tiger Furs"), TEXT("DEF +15% | HP +20 | Roll 1.04x | Stam +8%")) ]
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 2.f)
						[
							SNew(STextBlock).Text(FText::FromString(TEXT("GUARDIAN RELICS  ·  ONE SLOT")))
							.Font(AshboundInvUI::Font(11, true)).ColorAndOpacity(AshboundInvUI::Gold)
						]
						+ SVerticalBox::Slot().AutoHeight()[ RelicRow ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 16.0f, 0.0f, 0.0f)
						[
							SNew(SSeparator).ColorAndOpacity(AshboundInvUI::DimGold)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("Press [I] or [Esc] to return to combat  |  Loadout auto-saves.")))
							.Justification(ETextJustify::Center)
							.Font(AshboundInvUI::Font(10))
							.ColorAndOpacity(AshboundInvUI::Muted)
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

FReply UAshboundInventoryWidget::HandleEquipWeapon(EPlayerWeaponType Weapon)
{
	if (!CachedPlayer.IsValid())
	{
		return FReply::Handled();
	}
	CachedPlayer->EquipWeapon(Weapon, /*bPlayAudio=*/true);
	CachedWeapon = CachedPlayer->GetEquippedWeapon();
	OnEquipmentChanged.ExecuteIfBound();
	return FReply::Handled();
}

FReply UAshboundInventoryWidget::HandleEquipArmor(EPlayerArmorType Armor)
{
	if (!CachedPlayer.IsValid())
	{
		return FReply::Handled();
	}
	CachedPlayer->EquipArmor(Armor, /*bPlayAudio=*/true);
	CachedArmor = CachedPlayer->GetEquippedArmor();
	OnEquipmentChanged.ExecuteIfBound();
	return FReply::Handled();
}

FReply UAshboundInventoryWidget::HandleCloseClicked()
{
	OnCloseRequested.ExecuteIfBound();
	return FReply::Handled();
}

FText UAshboundInventoryWidget::GetActiveWeaponTitle() const
{
	return FText::FromString(AshboundInvUI::WeaponName(GetDisplayedWeapon()));
}

FText UAshboundInventoryWidget::GetActiveWeaponStats() const
{
	const float StrMult = CachedPlayer.IsValid() ? (1.0f + (CachedPlayer->GetStrengthLevel() - 1) * 0.05f) : 1.0f;
	switch (GetDisplayedWeapon())
	{
	case EPlayerWeaponType::WarHammer: return FText::FromString(FString::Printf(TEXT("Effective DMG %.2fx | Stance 1.45x | SPD 0.86x | STA 1.38x"), 1.20f * StrMult));
	case EPlayerWeaponType::BattleAxe: return FText::FromString(FString::Printf(TEXT("Effective DMG %.2fx | Stance 1.15x | SPD 0.90x | STA 1.20x"), 1.05f * StrMult));
	default: return FText::FromString(FString::Printf(TEXT("Effective DMG %.2fx | Stance 0.90x | SPD 1.00x | STA 1.00x"), 0.85f * StrMult));
	}
}

FText UAshboundInventoryWidget::GetActiveArmorTitle() const
{
	return FText::FromString(AshboundInvUI::ArmorName(GetDisplayedArmor()));
}

FText UAshboundInventoryWidget::GetActiveArmorStats() const
{
	switch (GetDisplayedArmor())
	{
	case EPlayerArmorType::Dragonlord: return FText::FromString(TEXT("DMG Taken 0.72x | HP +35 | Roll 0.90x"));
	case EPlayerArmorType::Novaborn:   return FText::FromString(TEXT("DMG Taken 1.08x | HP +10 | Roll 1.14x"));
	case EPlayerArmorType::WhiteTiger: return FText::FromString(TEXT("DMG Taken 0.85x | HP +20 | Roll 1.04x"));
	default: return FText::FromString(TEXT("DMG Taken 1.00x | HP +0 | Roll 1.00x"));
	}
}
