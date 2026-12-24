#include "UI/AshboundHUDWidget.h"
#include "AshboundCharacter.h"
#include "AI/AshboundBossCharacter.h"
#include "AI/AshboundCreatureBoss.h"
#include "AI/CombatAIComponent.h"
#include "World/BossArenaGate.h"
#include "World/GrapplePoint.h"
#include "World/AshboundWorldSubsystem.h"
#include "AI/AshboundEnemy.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Components/ProstheticComponent.h"
#include "Components/GrappleComponent.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace AshboundHUDStyle
{
	struct FCineSavedFade
	{
		float Alpha = 0.0f;
		FLinearColor Color = FLinearColor(0.20f, 0.015f, 0.015f, 0.0f);
	};
	static TMap<TWeakObjectPtr<const UAshboundHUDWidget>, FCineSavedFade> GCineSavedFades;

	static FString GetReadableEnemyName(const AActor* Target)
	{
		if (!Target)
		{
			return TEXT("ASHEN GUARD");
		}
#if WITH_EDITOR
		FString Raw = Target->GetActorLabel();
#else
		FString Raw = Target->GetName();
#endif
		Raw.TrimStartAndEndInline();
		const bool bAutoNamed = Raw.IsEmpty()
			|| Raw.StartsWith(TEXT("BP_"))
			|| Raw.Contains(TEXT("Dummy"))
			|| Raw.Contains(TEXT("_C_"))
			|| Raw.Contains(TEXT("AshboundEnemy_"))
			|| Raw.Contains(TEXT("Default__"));
		if (bAutoNamed)
		{
			return TEXT("ASHEN GUARD");
		}
		Raw.ReplaceInline(TEXT("_"), TEXT(" "));
		Raw.TrimStartAndEndInline();
		return Raw.IsEmpty() ? FString(TEXT("ASHEN GUARD")) : Raw.ToUpper();
	}
	static const FLinearColor GoldEdge(0.74f, 0.59f, 0.34f, 0.88f);
	static const FLinearColor BronzeBevel(0.13f, 0.11f, 0.10f, 0.94f);
	static const FLinearColor TroughBg(0.024f, 0.020f, 0.019f, 0.94f);
	static const FLinearColor CardBg(0.028f, 0.025f, 0.023f, 0.84f);
	static const FLinearColor CrimsonFill(0.56f, 0.075f, 0.085f, 1.0f);
	static const FLinearColor GoldTrail(0.92f, 0.80f, 0.52f, 0.86f);
	static const FLinearColor EmeraldFill(0.14f, 0.46f, 0.24f, 1.0f);
	static const FLinearColor EmeraldTrail(0.52f, 0.80f, 0.58f, 0.70f);
	static const FLinearColor BoneText(0.94f, 0.90f, 0.82f, 1.0f);
	static const FLinearColor MutedText(0.74f, 0.69f, 0.60f, 0.68f);
	static const FLinearColor SheenWhite(1.0f, 0.96f, 0.88f, 0.14f);

	static TWeakObjectPtr<UFont> GSerifRegular;
	static TWeakObjectPtr<UFont> GSerifBold;

	static FSlateFontInfo MakeFont(int32 Size, bool bBold = true)
	{
		if (bBold && !GSerifBold.IsValid())
		{
			GSerifBold = LoadObject<UFont>(nullptr, TEXT("/Game/Ashbound/UI/Fonts/F_AshboundSerifBold.F_AshboundSerifBold"));
		}
		if (!bBold && !GSerifRegular.IsValid())
		{
			GSerifRegular = LoadObject<UFont>(nullptr, TEXT("/Game/Ashbound/UI/Fonts/F_AshboundSerif.F_AshboundSerif"));
		}
		UFont* Chosen = bBold ? GSerifBold.Get() : GSerifRegular.Get();
		if (Chosen)
		{
			FSlateFontInfo Info(Chosen, Size);
			Info.LetterSpacing = bBold ? 55 : 22;
			return Info;
		}
		FSlateFontInfo Fallback = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
		Fallback.LetterSpacing = bBold ? 40 : 15;
		return Fallback;
	}
}

void UAshboundHUDWidget::ResetRuntimeCaches()
{
	bWeaponIconDirty = true;
	bToolTextDirty = true;
	bPlayerTrailInitialized = false;
	bLastStaminaMode = true;
	LastTargetHealth = -1.0f;
	ComboDamageTally = 0.0f;
	ComboDamageFadeEndTime = 0.0;
	LastAshShown = -1;
	LastLevelShown = -1;
	LastFlaskShown = -1;
	LastToolCountShown = -1;
	LastTargetActor.Reset();
	bRelicShownInitialized = false;
}

void UAshboundHUDWidget::ResetTransientPointers()
{
	ScreenFadeOverlay = nullptr;
	VitalsClusterRoot = nullptr;
	LevelCrestText = nullptr;
	OrnateHPSizeBox = nullptr;
	OrnateHPTrailBar = nullptr;
	OrnateHPBar = nullptr;
	OrnateStamSizeBox = nullptr;
	OrnateStamTrailBar = nullptr;
	OrnateStamBar = nullptr;
	TargetClusterRoot = nullptr;
	OrnateTargetHPSizeBox = nullptr;
	OrnateTargetPostSizeBox = nullptr;
	OrnateTargetNameText = nullptr;
	OrnateTargetPipsText = nullptr;
	OrnateTargetDamageText = nullptr;
	OrnateTargetHPTrailBar = nullptr;
	OrnateTargetHPBar = nullptr;
	OrnateTargetPostureBar = nullptr;
	MiniBarRoots.Empty();
	MiniBarHP.Empty();
	MiniBarPosture.Empty();
	MiniBarLoSAccumulator = 0.0f;
	MiniBarLoSCache.Empty();
	QuickSlotsRoot = nullptr;
	ActiveWeaponIconImg = nullptr;
	ActiveWeaponNameText = nullptr;
	QuickFlaskCountText = nullptr;
	QuickToolNameText = nullptr;
	QuickToolCountText = nullptr;
	AshClusterRoot = nullptr;
	AshCounterText = nullptr;
	AshGainPopupText = nullptr;
	JourneyGuideRoot = nullptr;
	JourneyGuideHeading = nullptr;
	JourneyGuideBody = nullptr;
	WorldNoticeRoot = nullptr;
	WorldNoticeHeading = nullptr;
	WorldNoticeBody = nullptr;
	RelicBadgeRoot = nullptr;
	RelicBadgeText = nullptr;
	ResetRuntimeCaches();
}

void UAshboundHUDWidget::BuildOrnateHUD(UCanvasPanel* RootCanvas)
{
	if (!RootCanvas || !WidgetTree)
	{
		return;
	}

	auto StyleTransparentBar = [](UProgressBar* Bar, const FLinearColor& FillCol)
	{
		FProgressBarStyle S = Bar->GetWidgetStyle();
		S.BackgroundImage.TintColor = FSlateColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
		S.FillImage.DrawAs = ESlateBrushDrawType::Box;
		S.FillImage.TintColor = FSlateColor(FLinearColor::White);
		Bar->SetWidgetStyle(S);
		Bar->SetFillColorAndOpacity(FillCol);
	};

	auto MakeFramedBar = [&](const TCHAR* Name, float Width, float Height, const FLinearColor& FillCol, const FLinearColor& TrailCol,
		TObjectPtr<USizeBox>& OutSize, TObjectPtr<UProgressBar>& OutTrail, TObjectPtr<UProgressBar>& OutMain) -> UWidget*
	{
		OutSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), *FString::Printf(TEXT("%s_Sz"), Name));
		OutSize->SetWidthOverride(Width);
		OutSize->SetHeightOverride(Height);

		UBorder* GoldOuter = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("%s_Gold"), Name));
		GoldOuter->SetBrushColor(AshboundHUDStyle::GoldEdge);
		GoldOuter->SetPadding(FMargin(1.5f));

		UBorder* BronzeMid = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("%s_Bronze"), Name));
		BronzeMid->SetBrushColor(AshboundHUDStyle::BronzeBevel);
		BronzeMid->SetPadding(FMargin(2.0f));

		UBorder* Trough = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("%s_Trough"), Name));
		Trough->SetBrushColor(AshboundHUDStyle::TroughBg);
		Trough->SetPadding(FMargin(0.0f));

		UOverlay* Stack = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), *FString::Printf(TEXT("%s_Stack"), Name));

		OutTrail = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), *FString::Printf(TEXT("%s_Trail"), Name));
		OutTrail->SetPercent(1.0f);
		StyleTransparentBar(OutTrail, TrailCol);
		if (UOverlaySlot* TS = Stack->AddChildToOverlay(OutTrail))
		{
			TS->SetHorizontalAlignment(HAlign_Fill);
			TS->SetVerticalAlignment(VAlign_Fill);
		}

		OutMain = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), *FString::Printf(TEXT("%s_Main"), Name));
		OutMain->SetPercent(1.0f);
		StyleTransparentBar(OutMain, FillCol);
		if (UOverlaySlot* MS = Stack->AddChildToOverlay(OutMain))
		{
			MS->SetHorizontalAlignment(HAlign_Fill);
			MS->SetVerticalAlignment(VAlign_Fill);
		}

		// Subtle top lacquer sheen strip for crisp AAA depth!
		UBorder* Sheen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("%s_Sheen"), Name));
		Sheen->SetBrushColor(AshboundHUDStyle::SheenWhite);
		USizeBox* SheenSz = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), *FString::Printf(TEXT("%s_SheenSz"), Name));
		SheenSz->SetHeightOverride(FMath::Max(2.0f, Height * 0.28f));
		SheenSz->SetContent(Sheen);
		if (UOverlaySlot* SS = Stack->AddChildToOverlay(SheenSz))
		{
			SS->SetHorizontalAlignment(HAlign_Fill);
			SS->SetVerticalAlignment(VAlign_Top);
		}

		Trough->SetContent(Stack);
		BronzeMid->SetContent(Trough);
		GoldOuter->SetContent(BronzeMid);
		OutSize->SetContent(GoldOuter);
		return OutSize;
	};

	// Screen fade / low-HP crimson pulse layer
	ScreenFadeOverlay = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ScreenFadeOverlay"));
	ScreenFadeOverlay->SetBrushColor(FLinearColor(0.20f, 0.015f, 0.015f, 0.0f));
	ScreenFadeOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* FadeSlot = RootCanvas->AddChildToCanvas(ScreenFadeOverlay))
	{
		FadeSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		FadeSlot->SetOffsets(FMargin(0.0f));
		FadeSlot->SetZOrder(5);
	}

	// 1. TOP-LEFT: ORNATE LEVEL CREST + HP & STAMINA BARS (ZERO OVERLAP WITH BOTTOM-LEFT SLOTS!)
	UHorizontalBox* VitalsRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ER_VitalsRoot"));
	UBorder* CrestGold = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ER_CrestGold"));
	CrestGold->SetBrushColor(AshboundHUDStyle::GoldEdge);
	CrestGold->SetPadding(FMargin(1.5f));
	UBorder* CrestBg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ER_CrestBg"));
	CrestBg->SetBrushColor(AshboundHUDStyle::CardBg);
	CrestBg->SetHorizontalAlignment(HAlign_Center);
	CrestBg->SetVerticalAlignment(VAlign_Center);
	UVerticalBox* CrestTextBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ER_CrestTexts"));
	UTextBlock* LvlHdr = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_LvlHdr"));
	LvlHdr->SetText(FText::FromString(TEXT("LVL")));
	LvlHdr->SetFont(AshboundHUDStyle::MakeFont(8, true));
	LvlHdr->SetColorAndOpacity(FSlateColor(AshboundHUDStyle::GoldEdge));
	LvlHdr->SetJustification(ETextJustify::Center);
	LevelCrestText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_LvlVal"));
	LevelCrestText->SetText(FText::FromString(TEXT("1")));
	LevelCrestText->SetFont(AshboundHUDStyle::MakeFont(18, true));
	LevelCrestText->SetColorAndOpacity(FSlateColor(AshboundHUDStyle::BoneText));
	LevelCrestText->SetJustification(ETextJustify::Center);
	CrestTextBox->AddChildToVerticalBox(LvlHdr);
	CrestTextBox->AddChildToVerticalBox(LevelCrestText);
	CrestBg->SetContent(CrestTextBox);
	USizeBox* CrestSz = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ER_CrestSz"));
	CrestSz->SetWidthOverride(54.0f);
	CrestSz->SetHeightOverride(54.0f);
	CrestSz->SetContent(CrestBg);
	CrestGold->SetContent(CrestSz);
	VitalsRow->AddChildToHorizontalBox(CrestGold)->SetVerticalAlignment(VAlign_Center);

	UVerticalBox* BarsCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ER_BarsCol"));
	UWidget* HPBarWidget = MakeFramedBar(TEXT("OrnateHP"), 340.0f, 14.0f, AshboundHUDStyle::CrimsonFill, AshboundHUDStyle::GoldTrail,
		OrnateHPSizeBox, OrnateHPTrailBar, OrnateHPBar);
	UWidget* StamBarWidget = MakeFramedBar(TEXT("OrnateStam"), 255.0f, 9.0f, AshboundHUDStyle::EmeraldFill, AshboundHUDStyle::EmeraldTrail,
		OrnateStamSizeBox, OrnateStamTrailBar, OrnateStamBar);
	BarsCol->AddChildToVerticalBox(HPBarWidget)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 7.0f));
	BarsCol->AddChildToVerticalBox(StamBarWidget);
	UHorizontalBoxSlot* BarsSlot = VitalsRow->AddChildToHorizontalBox(BarsCol);
	BarsSlot->SetPadding(FMargin(10.0f, 0.0f, 0.0f, 0.0f));
	BarsSlot->SetVerticalAlignment(VAlign_Center);

	VitalsClusterRoot = VitalsRow;
	if (UCanvasPanelSlot* VSlot = RootCanvas->AddChildToCanvas(VitalsRow))
	{
		VSlot->SetAnchors(FAnchors(0.0f, 0.0f, 0.0f, 0.0f));
		VSlot->SetAlignment(FVector2D(0.0f, 0.0f));
		VSlot->SetPosition(FVector2D(28.0f, 24.0f));
		VSlot->SetAutoSize(true);
		VSlot->SetZOrder(2);
	}

	// 2. TOP-CENTER: ORNATE BOSS / TARGET BAR
	UVerticalBox* TargetCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ER_TargetRoot"));
	UHorizontalBox* NameRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ER_TargetNameRow"));
	OrnateTargetPipsText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_TargetPips"));
	OrnateTargetPipsText->SetText(FText::FromString(TEXT("\u2020")));
	OrnateTargetPipsText->SetFont(AshboundHUDStyle::MakeFont(12, true));
	OrnateTargetPipsText->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.24f, 0.16f, 1.0f)));
	NameRow->AddChildToHorizontalBox(OrnateTargetPipsText)->SetPadding(FMargin(0.0f, 0.0f, 10.0f, 0.0f));

	OrnateTargetNameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_TargetName"));
	OrnateTargetNameText->SetText(FText::FromString(TEXT("ASHEN SAMURAI")));
	OrnateTargetNameText->SetFont(AshboundHUDStyle::MakeFont(14, true));
	OrnateTargetNameText->SetColorAndOpacity(FSlateColor(AshboundHUDStyle::BoneText));
	OrnateTargetNameText->SetShadowOffset(FVector2D(1.5f, 1.5f));
	OrnateTargetNameText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f));
	NameRow->AddChildToHorizontalBox(OrnateTargetNameText);
	OrnateTargetDamageText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_TargetComboDmg"));
	OrnateTargetDamageText->SetText(FText::GetEmpty());
	OrnateTargetDamageText->SetFont(AshboundHUDStyle::MakeFont(15, true));
	OrnateTargetDamageText->SetColorAndOpacity(FSlateColor(FLinearColor(0.98f, 0.85f, 0.45f, 0.0f)));
	OrnateTargetDamageText->SetShadowOffset(FVector2D(1.5f, 1.5f));
	OrnateTargetDamageText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.90f));
	NameRow->AddChildToHorizontalBox(OrnateTargetDamageText)->SetPadding(FMargin(18.0f, 0.0f, 0.0f, 0.0f));
	// Wrap boss/target name in a horizontally feathered dark scrim so titles read crisply over bright clouds!
	UTexture2D* TitleScrimTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ashbound/UI/T_TitleBannerScrim.T_TitleBannerScrim"));
	UBorder* NameScrim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ER_TargetNameScrim"));
	if (TitleScrimTex)
	{
		FSlateBrush SB;
		SB.SetResourceObject(TitleScrimTex);
		SB.DrawAs = ESlateBrushDrawType::Image;
		SB.TintColor = FSlateColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.85f));
		NameScrim->SetBrush(SB);
	}
	else
	{
		NameScrim->SetBrushColor(FLinearColor(0.01f, 0.008f, 0.007f, 0.35f));
	}
	NameScrim->SetPadding(FMargin(56.0f, 4.0f));
	NameScrim->SetContent(NameRow);
	UVerticalBoxSlot* NameSlot = TargetCol->AddChildToVerticalBox(NameScrim);
	NameSlot->SetHorizontalAlignment(HAlign_Center);
	NameSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 2.0f));

	UWidget* TgtHPWidget = MakeFramedBar(TEXT("OrnateTgtHP"), 620.0f, 15.0f, AshboundHUDStyle::CrimsonFill, AshboundHUDStyle::GoldTrail,
		OrnateTargetHPSizeBox, OrnateTargetHPTrailBar, OrnateTargetHPBar);
	TargetCol->AddChildToVerticalBox(TgtHPWidget)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));

	OrnateTargetPostSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("OrnateTgtPost_Sz"));
	OrnateTargetPostSizeBox->SetWidthOverride(420.0f);
	OrnateTargetPostSizeBox->SetHeightOverride(6.0f);
	UBorder* PostFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("OrnateTgtPost_Frame"));
	PostFrame->SetBrushColor(AshboundHUDStyle::BronzeBevel);
	PostFrame->SetPadding(FMargin(1.0f));
	OrnateTargetPostureBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("OrnateTgtPost_Bar"));
	OrnateTargetPostureBar->SetPercent(0.0f);
	StyleTransparentBar(OrnateTargetPostureBar, FLinearColor(0.95f, 0.68f, 0.14f, 1.0f));
	PostFrame->SetContent(OrnateTargetPostureBar);
	OrnateTargetPostSizeBox->SetContent(PostFrame);
	UVerticalBoxSlot* PostSlot = TargetCol->AddChildToVerticalBox(OrnateTargetPostSizeBox);
	PostSlot->SetHorizontalAlignment(HAlign_Center);

	TargetCol->SetVisibility(ESlateVisibility::Collapsed);
	TargetClusterRoot = TargetCol;
	if (UCanvasPanelSlot* TSlot = RootCanvas->AddChildToCanvas(TargetCol))
	{
		TSlot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
		TSlot->SetAlignment(FVector2D(0.5f, 0.0f));
		TSlot->SetPosition(FVector2D(0.0f, 24.0f));
		TSlot->SetAutoSize(true);
		TSlot->SetZOrder(2);
	}

	// 3. BOTTOM-LEFT: GENEROUS 92x92 ELDEN RING QUICK-SLOTS (ZERO OVERLAP!)
	UTexture2D* SharedSlotGradTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ashbound/UI/T_SlotGradient.T_SlotGradient"));
	auto AddCornerTicks = [&](UOverlay* Stack, const TCHAR* Prefix)
	{
		const FLinearColor TickCol(0.92f, 0.77f, 0.45f, 0.85f);
		auto MakeTick = [&](const TCHAR* Suffix, float W, float H, EHorizontalAlignment HA, EVerticalAlignment VA)
		{
			USizeBox* TSz = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), *FString::Printf(TEXT("%s_%sSz"), Prefix, Suffix));
			TSz->SetWidthOverride(W);
			TSz->SetHeightOverride(H);
			UBorder* TB = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("%s_%s"), Prefix, Suffix));
			TB->SetBrushColor(TickCol);
			TSz->SetContent(TB);
			if (UOverlaySlot* OS = Stack->AddChildToOverlay(TSz))
			{
				OS->SetHorizontalAlignment(HA);
				OS->SetVerticalAlignment(VA);
			}
		};
		MakeTick(TEXT("TLH"), 7.0f, 1.5f, HAlign_Left,  VAlign_Top);
		MakeTick(TEXT("TLV"), 1.5f, 7.0f, HAlign_Left,  VAlign_Top);
		MakeTick(TEXT("TRH"), 7.0f, 1.5f, HAlign_Right, VAlign_Top);
		MakeTick(TEXT("TRV"), 1.5f, 7.0f, HAlign_Right, VAlign_Top);
		MakeTick(TEXT("BLH"), 7.0f, 1.5f, HAlign_Left,  VAlign_Bottom);
		MakeTick(TEXT("BLV"), 1.5f, 7.0f, HAlign_Left,  VAlign_Bottom);
		MakeTick(TEXT("BRH"), 7.0f, 1.5f, HAlign_Right, VAlign_Bottom);
		MakeTick(TEXT("BRV"), 1.5f, 7.0f, HAlign_Right, VAlign_Bottom);
	};
	auto MakeSlotCard = [&](const TCHAR* Name, float Size, UWidget* Inner, const FLinearColor& BgCol, const FLinearColor& AccentCol) -> UBorder*
	{
		UBorder* Outer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("%s_Frame"), Name));
		Outer->SetBrushColor(AshboundHUDStyle::GoldEdge);
		Outer->SetPadding(FMargin(1.5f));
		UBorder* Bevel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("%s_Bev"), Name));
		Bevel->SetBrushColor(AshboundHUDStyle::BronzeBevel);
		Bevel->SetPadding(FMargin(2.0f));
		UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("%s_Bg"), Name));
		if (SharedSlotGradTex)
		{
			FSlateBrush GB;
			GB.SetResourceObject(SharedSlotGradTex);
			GB.DrawAs = ESlateBrushDrawType::Image;
			GB.TintColor = FSlateColor(FLinearColor(BgCol.R * 3.8f + 0.14f, BgCol.G * 3.8f + 0.14f, BgCol.B * 3.8f + 0.14f, BgCol.A));
			Card->SetBrush(GB);
		}
		else
		{
			Card->SetBrushColor(BgCol);
		}
		UOverlay* CardStack = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), *FString::Printf(TEXT("%s_Ov"), Name));
		if (Inner)
		{
			if (UOverlaySlot* IS = CardStack->AddChildToOverlay(Inner))
			{
				IS->SetHorizontalAlignment(HAlign_Center);
				IS->SetVerticalAlignment(VAlign_Center);
			}
		}
		AddCornerTicks(CardStack, Name);
		UBorder* Stripe = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("%s_Stripe"), Name));
		Stripe->SetBrushColor(AccentCol);
		USizeBox* StripeSz = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), *FString::Printf(TEXT("%s_StripeSz"), Name));
		StripeSz->SetHeightOverride(3.0f);
		StripeSz->SetContent(Stripe);
		if (UOverlaySlot* AS = CardStack->AddChildToOverlay(StripeSz))
		{
			AS->SetHorizontalAlignment(HAlign_Fill);
			AS->SetVerticalAlignment(VAlign_Bottom);
		}
		Card->SetContent(CardStack);
		const float InnerSize = FMath::Max(16.0f, Size - 7.0f); // Account for 2*(1.5+2.0) border padding
		USizeBox* Sizer = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), *FString::Printf(TEXT("%s_Sz"), Name));
		Sizer->SetWidthOverride(InnerSize);
		Sizer->SetHeightOverride(InnerSize);
		Sizer->SetContent(Card);
		Bevel->SetContent(Sizer);
		Outer->SetContent(Bevel);
		return Outer;
	};

	UHorizontalBox* SlotsRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ER_QuickSlots"));
	UVerticalBox* WpnBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ER_WpnBox"));
	ActiveWeaponIconImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ER_WeaponIcon"));
	ActiveWeaponIconImg->SetDesiredSizeOverride(FVector2D(52.0f, 52.0f));
	ActiveWeaponIconImg->SetColorAndOpacity(FLinearColor::White);
	if (IconSwordTex)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(IconSwordTex);
		Brush.ImageSize = FVector2D(52.0f, 52.0f);
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.TintColor = FSlateColor(FLinearColor::White);
		ActiveWeaponIconImg->SetBrush(Brush);
	}
	USizeBox* WpnImgSz = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ER_WeaponIconSz"));
	WpnImgSz->SetWidthOverride(52.0f);
	WpnImgSz->SetHeightOverride(52.0f);
	WpnImgSz->SetContent(ActiveWeaponIconImg);
	WpnBox->AddChildToVerticalBox(WpnImgSz)->SetHorizontalAlignment(HAlign_Center);
	ActiveWeaponNameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_WeaponName"));
	ActiveWeaponNameText->SetText(FText::FromString(TEXT("SWORD")));
	ActiveWeaponNameText->SetFont(AshboundHUDStyle::MakeFont(11, true));
	ActiveWeaponNameText->SetColorAndOpacity(FSlateColor(AshboundHUDStyle::GoldEdge));
	ActiveWeaponNameText->SetJustification(ETextJustify::Center);
	WpnBox->AddChildToVerticalBox(ActiveWeaponNameText)->SetHorizontalAlignment(HAlign_Center);
	SlotsRow->AddChildToHorizontalBox(MakeSlotCard(TEXT("Wpn"), 92.0f, WpnBox, AshboundHUDStyle::CardBg, AshboundHUDStyle::GoldEdge))
		->SetPadding(FMargin(0.0f, 0.0f, 12.0f, 0.0f));

	UVerticalBox* FlaskBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ER_FlaskBox"));
	QuickFlaskCountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_FlaskCount"));
	QuickFlaskCountText->SetText(FText::FromString(TEXT("0")));
	QuickFlaskCountText->SetFont(AshboundHUDStyle::MakeFont(26, true));
	QuickFlaskCountText->SetColorAndOpacity(FSlateColor(AshboundHUDStyle::BoneText));
	QuickFlaskCountText->SetJustification(ETextJustify::Center);
	UTextBlock* FlaskLbl = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_FlaskLbl"));
	FlaskLbl->SetText(FText::FromString(TEXT("FLASK [R]")));
	FlaskLbl->SetFont(AshboundHUDStyle::MakeFont(11, true));
	FlaskLbl->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.50f, 0.40f, 0.98f)));
	FlaskLbl->SetJustification(ETextJustify::Center);
	FlaskBox->AddChildToVerticalBox(QuickFlaskCountText);
	FlaskBox->AddChildToVerticalBox(FlaskLbl)->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
	SlotsRow->AddChildToHorizontalBox(MakeSlotCard(TEXT("Flk"), 92.0f, FlaskBox, FLinearColor(0.11f, 0.036f, 0.036f, 0.92f), AshboundHUDStyle::CrimsonFill))
		->SetPadding(FMargin(0.0f, 0.0f, 12.0f, 0.0f));

	UVerticalBox* ToolBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ER_ToolBox"));
	QuickToolCountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_ToolCount"));
	QuickToolCountText->SetText(FText::FromString(TEXT("0")));
	QuickToolCountText->SetFont(AshboundHUDStyle::MakeFont(26, true));
	QuickToolCountText->SetColorAndOpacity(FSlateColor(AshboundHUDStyle::BoneText));
	QuickToolCountText->SetJustification(ETextJustify::Center);
	QuickToolNameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_ToolName"));
	QuickToolNameText->SetText(FText::FromString(TEXT("KUNAI [X]")));
	QuickToolNameText->SetFont(AshboundHUDStyle::MakeFont(11, true));
	QuickToolNameText->SetColorAndOpacity(FSlateColor(AshboundHUDStyle::GoldEdge));
	QuickToolNameText->SetJustification(ETextJustify::Center);
	ToolBox->AddChildToVerticalBox(QuickToolCountText);
	ToolBox->AddChildToVerticalBox(QuickToolNameText)->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
	SlotsRow->AddChildToHorizontalBox(MakeSlotCard(TEXT("Tol"), 92.0f, ToolBox, FLinearColor(0.045f, 0.048f, 0.058f, 0.92f), AshboundHUDStyle::GoldEdge));

	QuickSlotsRoot = SlotsRow;
	if (UCanvasPanelSlot* QSlot = RootCanvas->AddChildToCanvas(SlotsRow))
	{
		QSlot->SetAnchors(FAnchors(0.0f, 1.0f, 0.0f, 1.0f));
		QSlot->SetAlignment(FVector2D(0.0f, 1.0f));
		QSlot->SetPosition(FVector2D(28.0f, -26.0f));
		QSlot->SetAutoSize(true);
		QSlot->SetZOrder(2);
	}

	// 4. BOTTOM-RIGHT: ASH COUNTER + POPUP + MUTED HINT
	UVerticalBox* RightStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ER_RightStack"));
	AshGainPopupText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_AshPopup"));
	AshGainPopupText->SetText(FText::GetEmpty());
	AshGainPopupText->SetFont(AshboundHUDStyle::MakeFont(13, true));
	AshGainPopupText->SetColorAndOpacity(FSlateColor(FLinearColor(0.96f, 0.82f, 0.42f, 0.0f)));
	AshGainPopupText->SetJustification(ETextJustify::Right);
	RightStack->AddChildToVerticalBox(AshGainPopupText)->SetPadding(FMargin(0.0f, 0.0f, 4.0f, 4.0f));

	UBorder* AshFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ER_AshFrame"));
	AshFrame->SetBrushColor(AshboundHUDStyle::GoldEdge);
	AshFrame->SetPadding(FMargin(1.5f));
	UBorder* AshBev = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ER_AshBev"));
	AshBev->SetBrushColor(AshboundHUDStyle::BronzeBevel);
	AshBev->SetPadding(FMargin(2.0f));
	UBorder* AshBg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ER_AshBg"));
	AshBg->SetBrushColor(AshboundHUDStyle::CardBg);
	AshBg->SetPadding(FMargin(18.0f, 7.0f));
	AshCounterText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_AshCount"));
	AshCounterText->SetText(FText::FromString(TEXT("ASH  0")));
	AshCounterText->SetFont(AshboundHUDStyle::MakeFont(14, true));
	AshCounterText->SetColorAndOpacity(FSlateColor(AshboundHUDStyle::BoneText));
	AshCounterText->SetJustification(ETextJustify::Right);
	AshBg->SetContent(AshCounterText);
	AshBev->SetContent(AshBg);
	AshFrame->SetContent(AshBev);
	if (UVerticalBoxSlot* AshSlot = RightStack->AddChildToVerticalBox(AshFrame))
	{
		AshSlot->SetHorizontalAlignment(HAlign_Right);
	}

	UBorder* HintBg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ER_HintBg"));
	HintBg->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
	HintBg->SetPadding(FMargin(6.0f, 2.0f));
	UTextBlock* HintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_Hint"));
	const bool bWorldAtlas = GetWorld() && UWorld::RemovePIEPrefix(GetWorld()->GetMapName()).Contains(TEXT("L_AshboundWorld"));
	HintText->SetText(FText::FromString(bWorldAtlas ? TEXT("[H] Horse   [Shift] Gallop/Roll   [M] Map   [I] Gear   [E] Interact   [Esc] Menu") : TEXT("[I] Gear   [E] Grace   [Esc] Menu")));
	HintText->SetFont(AshboundHUDStyle::MakeFont(10, false));
	HintText->SetColorAndOpacity(FSlateColor(FLinearColor(0.90f, 0.85f, 0.75f, 0.72f)));
	HintText->SetShadowOffset(FVector2D(1.5f, 1.5f));
	HintText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.92f));
	HintText->SetJustification(ETextJustify::Right);
	HintBg->SetContent(HintText);
	if (UVerticalBoxSlot* HS = RightStack->AddChildToVerticalBox(HintBg))
	{
		HS->SetHorizontalAlignment(HAlign_Right);
		HS->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
	}

	AshClusterRoot = RightStack;
	if (UCanvasPanelSlot* RSlot = RootCanvas->AddChildToCanvas(RightStack))
	{
		RSlot->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
		RSlot->SetAlignment(FVector2D(1.0f, 1.0f));
		RSlot->SetPosition(FVector2D(-28.0f, -24.0f));
		RSlot->SetAutoSize(true);
		RSlot->SetZOrder(2);
	}

	// 5. POOLED WORLD-SPACE MINI HP/STANCE BARS FOR DAMAGED NON-LOCKED ENEMIES
	MiniBarRoots.Empty();
	MiniBarHP.Empty();
	MiniBarPosture.Empty();
	MiniBarLoSAccumulator = 0.0f;
	MiniBarLoSCache.Empty();
	for (int32 i = 0; i < 4; ++i)
	{
		UVerticalBox* MiniV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *FString::Printf(TEXT("ER_MiniRoot_%d"), i));
		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("ER_MiniFrame_%d"), i));
		Frame->SetBrushColor(AshboundHUDStyle::BronzeBevel);
		Frame->SetPadding(FMargin(1.0f));
		USizeBox* HPSz = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), *FString::Printf(TEXT("ER_MiniHPSz_%d"), i));
		HPSz->SetWidthOverride(92.0f);
		HPSz->SetHeightOverride(6.0f);
		UProgressBar* MHP = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), *FString::Printf(TEXT("ER_MiniHP_%d"), i));
		MHP->SetPercent(1.0f);
		StyleTransparentBar(MHP, AshboundHUDStyle::CrimsonFill);
		HPSz->SetContent(MHP);
		Frame->SetContent(HPSz);
		MiniV->AddChildToVerticalBox(Frame);

		USizeBox* PSz = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), *FString::Printf(TEXT("ER_MiniPSz_%d"), i));
		PSz->SetWidthOverride(76.0f);
		PSz->SetHeightOverride(3.0f);
		UProgressBar* MP = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), *FString::Printf(TEXT("ER_MiniPost_%d"), i));
		MP->SetPercent(0.0f);
		StyleTransparentBar(MP, FLinearColor(0.95f, 0.68f, 0.14f, 1.0f));
		PSz->SetContent(MP);
		MiniV->AddChildToVerticalBox(PSz)->SetHorizontalAlignment(HAlign_Center);

		MiniV->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* MSlot = RootCanvas->AddChildToCanvas(MiniV))
		{
			MSlot->SetAnchors(FAnchors(0.0f, 0.0f, 0.0f, 0.0f));
			MSlot->SetAlignment(FVector2D(0.5f, 1.0f));
			MSlot->SetAutoSize(true);
			MSlot->SetZOrder(1);
		}
		MiniBarRoots.Add(MiniV);
		MiniBarHP.Add(MHP);
		MiniBarPosture.Add(MP);
	}

	JourneyGuideHeading = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_JourneyHeading"));
	JourneyGuideHeading->SetFont(AshboundHUDStyle::MakeFont(12, true));
	JourneyGuideHeading->SetColorAndOpacity(FSlateColor(AshboundHUDStyle::GoldEdge));
	JourneyGuideHeading->SetShadowOffset(FVector2D(1.0f, 1.0f));
	JourneyGuideHeading->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
	JourneyGuideHeading->SetAutoWrapText(true);
	JourneyGuideBody = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_JourneyBody"));
	JourneyGuideBody->SetFont(AshboundHUDStyle::MakeFont(10, false));
	JourneyGuideBody->SetColorAndOpacity(FSlateColor(AshboundHUDStyle::BoneText));
	JourneyGuideBody->SetAutoWrapText(true);
	UVerticalBox* GuideCopy = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ER_JourneyCopy"));
	GuideCopy->AddChildToVerticalBox(JourneyGuideHeading)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));
	GuideCopy->AddChildToVerticalBox(JourneyGuideBody);
	UBorder* GuideInner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ER_JourneyInner"));
	GuideInner->SetBrushColor(FLinearColor(0.025f, 0.021f, 0.019f, 0.91f));
	GuideInner->SetPadding(FMargin(13.0f, 10.0f));
	GuideInner->SetContent(GuideCopy);
	JourneyGuideRoot = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ER_JourneyFrame"));
	JourneyGuideRoot->SetBrushColor(AshboundHUDStyle::GoldEdge);
	JourneyGuideRoot->SetPadding(FMargin(1.0f));
	JourneyGuideRoot->SetContent(GuideInner);
	JourneyGuideRoot->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* GuideSlot = RootCanvas->AddChildToCanvas(JourneyGuideRoot))
	{
		GuideSlot->SetAnchors(FAnchors(1.0f, 0.0f, 1.0f, 0.0f));
		GuideSlot->SetAlignment(FVector2D(1.0f, 0.0f));
		GuideSlot->SetPosition(FVector2D(-28.0f, 196.0f));
		GuideSlot->SetSize(FVector2D(440.0f, 70.0f));
		GuideSlot->SetZOrder(4);
	}

	// 6. CENTERED CINEMATIC ELDEN RING AREA-TITLE / WORLD NOTICE BANNER (hairline brass dividers, no boxy toast!)
	WorldNoticeHeading = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_WorldNoticeHeading"));
	WorldNoticeHeading->SetFont(AshboundHUDStyle::MakeFont(26, true));
	WorldNoticeHeading->SetColorAndOpacity(FSlateColor(AshboundHUDStyle::BoneText));
	WorldNoticeHeading->SetShadowOffset(FVector2D(0.0f, 2.0f));
	WorldNoticeHeading->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.92f));
	WorldNoticeHeading->SetJustification(ETextJustify::Center);
	WorldNoticeBody = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_WorldNoticeBody"));
	WorldNoticeBody->SetFont(AshboundHUDStyle::MakeFont(11, false));
	WorldNoticeBody->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.80f, 0.48f, 1.0f)));
	WorldNoticeBody->SetShadowOffset(FVector2D(0.0f, 1.5f));
	WorldNoticeBody->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.96f));
	WorldNoticeBody->SetJustification(ETextJustify::Center);
	auto MakeRule = [&](const TCHAR* RName) -> UWidget*
	{
		USizeBox* RSz = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), RName);
		RSz->SetWidthOverride(420.0f);
		RSz->SetHeightOverride(1.2f);
		UBorder* RLine = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("%s_L"), RName));
		RLine->SetBrushColor(FLinearColor(0.74f, 0.59f, 0.34f, 0.78f));
		RSz->SetContent(RLine);
		return RSz;
	};
	UVerticalBox* NoticeCopy = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ER_WorldNoticeCopy"));
	NoticeCopy->AddChildToVerticalBox(MakeRule(TEXT("ER_NoticeRuleTop")))->SetHorizontalAlignment(HAlign_Center);
	if (UVerticalBoxSlot* HS = NoticeCopy->AddChildToVerticalBox(WorldNoticeHeading))
	{
		HS->SetHorizontalAlignment(HAlign_Center);
		HS->SetPadding(FMargin(0.0f, 7.0f, 0.0f, 3.0f));
	}
	if (UVerticalBoxSlot* BS = NoticeCopy->AddChildToVerticalBox(WorldNoticeBody))
	{
		BS->SetHorizontalAlignment(HAlign_Center);
		BS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 7.0f));
	}
	NoticeCopy->AddChildToVerticalBox(MakeRule(TEXT("ER_NoticeRuleBot")))->SetHorizontalAlignment(HAlign_Center);
	WorldNoticeRoot = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ER_WorldNoticeFrame"));
	if (TitleScrimTex)
	{
		FSlateBrush WB;
		WB.SetResourceObject(TitleScrimTex);
		WB.DrawAs = ESlateBrushDrawType::Image;
		WB.TintColor = FSlateColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.92f));
		WorldNoticeRoot->SetBrush(WB);
	}
	else
	{
		WorldNoticeRoot->SetBrushColor(FLinearColor(0.01f, 0.008f, 0.007f, 0.28f));
	}
	WorldNoticeRoot->SetPadding(FMargin(88.0f, 14.0f));
	WorldNoticeRoot->SetContent(NoticeCopy);
	WorldNoticeRoot->SetRenderOpacity(0.0f);
	WorldNoticeRoot->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* NoticeSlot = RootCanvas->AddChildToCanvas(WorldNoticeRoot))
	{
		NoticeSlot->SetAnchors(FAnchors(0.5f, 0.135f, 0.5f, 0.135f));
		NoticeSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		NoticeSlot->SetAutoSize(true);
		NoticeSlot->SetZOrder(4);
	}

	// 7. SUBTLE EQUIPPED RELIC BADGE (under top-left vitals; hidden when None)
	RelicBadgeText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_RelicBadgeText"));
	RelicBadgeText->SetFont(AshboundHUDStyle::MakeFont(10, true));
	RelicBadgeText->SetColorAndOpacity(FSlateColor(AshboundHUDStyle::GoldEdge));
	UBorder* RelicInner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ER_RelicBadgeInner"));
	RelicInner->SetBrushColor(FLinearColor(0.038f, 0.034f, 0.028f, 0.88f));
	RelicInner->SetPadding(FMargin(10.0f, 4.0f));
	RelicInner->SetContent(RelicBadgeText);
	RelicBadgeRoot = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ER_RelicBadge"));
	RelicBadgeRoot->SetBrushColor(AshboundHUDStyle::BronzeBevel);
	RelicBadgeRoot->SetPadding(FMargin(1.0f));
	RelicBadgeRoot->SetContent(RelicInner);
	RelicBadgeRoot->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* RelicSlot = RootCanvas->AddChildToCanvas(RelicBadgeRoot))
	{
		RelicSlot->SetAnchors(FAnchors(0.0f, 0.0f, 0.0f, 0.0f));
		RelicSlot->SetAlignment(FVector2D(0.0f, 0.0f));
		RelicSlot->SetPosition(FVector2D(28.0f, 88.0f));
		RelicSlot->SetAutoSize(true);
		RelicSlot->SetZOrder(2);
	}
}

void UAshboundHUDWidget::SetCinematicMode(bool bActive)
{
	const bool bWasHidden = bCinematicHidden;
	bCinematicHidden = bActive;
	const ESlateVisibility Vis = bActive ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible;
	for (UWidget* W : { static_cast<UWidget*>(VitalsClusterRoot), static_cast<UWidget*>(QuickSlotsRoot), static_cast<UWidget*>(AshClusterRoot) })
	{
		if (W) { W->SetVisibility(Vis); }
	}
	if (bActive)
	{
		if (JourneyGuideRoot) { JourneyGuideRoot->SetVisibility(ESlateVisibility::Collapsed); }
		if (WorldNoticeRoot) { WorldNoticeRoot->SetVisibility(ESlateVisibility::Collapsed); }
		if (RelicBadgeRoot) { RelicBadgeRoot->SetVisibility(ESlateVisibility::Collapsed); }
		if (TargetClusterRoot) { TargetClusterRoot->SetVisibility(ESlateVisibility::Collapsed); }
		if (LockOnReticle) { LockOnReticle->SetVisibility(ESlateVisibility::Collapsed); }
		if (GrappleIndicatorText) { GrappleIndicatorText->SetVisibility(ESlateVisibility::Collapsed); }
		if (PerilousKanjiBanner) { PerilousKanjiBanner->SetVisibility(ESlateVisibility::Collapsed); }
		if (DeathblowPrompt) { DeathblowPrompt->SetVisibility(ESlateVisibility::Collapsed); }
		if (VictoryBannerText) { VictoryBannerText->SetVisibility(ESlateVisibility::Collapsed); }
		if (!bWasHidden)
		{
			AshboundHUDStyle::FCineSavedFade Saved;
			Saved.Alpha = ScreenFadeAlpha;
			if (ScreenFadeOverlay) { Saved.Color = ScreenFadeOverlay->GetBrushColor(); }
			AshboundHUDStyle::GCineSavedFades.Add(this, Saved);
		}
		if (ScreenFadeOverlay) { ScreenFadeOverlay->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f)); }
		ScreenFadeAlpha = 0.0f;
		for (UWidget* M : MiniBarRoots) { if (M) { M->SetVisibility(ESlateVisibility::Collapsed); } }
	}
	else
	{
		if (bWasHidden)
		{
			if (AshboundHUDStyle::FCineSavedFade* Saved = AshboundHUDStyle::GCineSavedFades.Find(this))
			{
				ScreenFadeAlpha = Saved->Alpha;
				if (ScreenFadeOverlay) { ScreenFadeOverlay->SetBrushColor(Saved->Color); }
				AshboundHUDStyle::GCineSavedFades.Remove(this);
			}
		}
		if (JourneyGuideRoot && bJourneyGuideVisible)
		{
			JourneyGuideRoot->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		if (WorldNoticeRoot && bWorldNoticeVisible)
		{
			WorldNoticeRoot->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		if (RelicBadgeRoot && LastRelicShown != EAshboundRelic::None)
		{
			RelicBadgeRoot->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
}

void UAshboundHUDWidget::SetJourneyGuide(const FText& Heading, const FText& Body, bool bVisible)
{
	bJourneyGuideVisible = bVisible;
	if (JourneyGuideHeading) { JourneyGuideHeading->SetText(Heading); }
	if (JourneyGuideBody) { JourneyGuideBody->SetText(Body); }
	if (JourneyGuideRoot)
	{
		JourneyGuideRoot->SetVisibility(bVisible && !bCinematicHidden ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UAshboundHUDWidget::SetWorldNotice(const FText& Heading, const FText& Body, bool bVisible)
{
	bWorldNoticeVisible = bVisible;
	if (bVisible)
	{
		if (WorldNoticeHeading) { WorldNoticeHeading->SetText(FText::FromString(Heading.ToString().ToUpper())); }
		if (WorldNoticeBody) { WorldNoticeBody->SetText(Body); }
		if (WorldNoticeRoot && !bCinematicHidden)
		{
			WorldNoticeRoot->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
}

void UAshboundHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	bDestroyed = false;
	SetVisibility(ESlateVisibility::HitTestInvisible);

	// Collapse ALL legacy flat WBP bars, text, AND unbound orphan backing borders/backdrops
	// (e.g. PlayerHealthBar_Frame, PlayerPostureBar_Frame, ControlsLegendBackdrop) so zero stuck boxes remain!
	if (WidgetTree)
	{
		if (UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree->RootWidget))
		{
			const TSet<UWidget*> KeepLegacy = {
				static_cast<UWidget*>(LockOnReticle),
				static_cast<UWidget*>(GrappleIndicatorText),
				static_cast<UWidget*>(PerilousKanjiBanner),
				static_cast<UWidget*>(DeathblowPrompt),
				static_cast<UWidget*>(VictoryBannerText)
			};
			for (UWidget* Child : RootCanvas->GetAllChildren())
			{
				if (!Child || KeepLegacy.Contains(Child)) { continue; }
				const FString Name = Child->GetName();
				if (Name.StartsWith(TEXT("ER_")) || Name == TEXT("ScreenFadeOverlay"))
				{
					continue;
				}
				Child->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		// Defense-in-depth: also collapse known orphan backing borders even if nested inside a panel.
		static const TSet<FName> KnownOrphanNames = {
			TEXT("PlayerHealthBar_Frame"),
			TEXT("PlayerPostureBar_Frame"),
			TEXT("ControlsLegendBackdrop")
		};
		WidgetTree->ForEachWidget([](UWidget* Widget)
		{
			if (Widget && KnownOrphanNames.Contains(Widget->GetFName()))
			{
				Widget->SetVisibility(ESlateVisibility::Collapsed);
			}
		});
	}
	for (UWidget* Legacy : {
		static_cast<UWidget*>(PlayerHealthBar), static_cast<UWidget*>(PlayerPostureBar),
		static_cast<UWidget*>(TargetHealthBar), static_cast<UWidget*>(TargetPostureBar),
		static_cast<UWidget*>(TargetDeathblowPipsText), static_cast<UWidget*>(BossNameplateText),
		static_cast<UWidget*>(GourdCountText), static_cast<UWidget*>(EmblemCountText),
		static_cast<UWidget*>(ControlsLegendText), static_cast<UWidget*>(PerilousKanjiBanner),
		static_cast<UWidget*>(DeathblowPrompt), static_cast<UWidget*>(LockOnReticle),
		static_cast<UWidget*>(GrappleIndicatorText), static_cast<UWidget*>(VictoryBannerText) })
	{
		if (Legacy) { Legacy->SetVisibility(ESlateVisibility::Collapsed); }
	}

	PerilousHideWorldTime = 0.0;
	ParryCueStartWorldTime = 0.0;
	ParryCueEndWorldTime = 0.0;
	VictoryHideWorldTime = 0.0;
	bParryCueActive = false;
	ParryCueAttacker.Reset();
	LastTargetActor.Reset();
	BaseIncomingLabel.Reset();

	if (!IconSwordTex) { IconSwordTex = Cast<UTexture2D>(FSoftObjectPath(TEXT("/Game/Ashbound/UI/Icons/T_Icon_Sword.T_Icon_Sword")).TryLoad()); }
	if (!IconHammerTex) { IconHammerTex = Cast<UTexture2D>(FSoftObjectPath(TEXT("/Game/Ashbound/UI/Icons/T_Icon_WarHammer.T_Icon_WarHammer")).TryLoad()); }
	if (!IconAxeTex) { IconAxeTex = Cast<UTexture2D>(FSoftObjectPath(TEXT("/Game/Ashbound/UI/Icons/T_Icon_Axe.T_Icon_Axe")).TryLoad()); }

	if (WidgetTree)
	{
		if (UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree->RootWidget))
		{
			if (!VitalsClusterRoot || !RootCanvas->HasChild(VitalsClusterRoot))
			{
				ResetTransientPointers();
				BuildOrnateHUD(RootCanvas);
			}
		}
	}
	CacheAndBindPlayer();
}

void UAshboundHUDWidget::NativeDestruct()
{
	bDestroyed = true;
	if (CachedPlayer.IsValid())
	{
		if (UCombatStateComponent* CombatState = CachedPlayer->GetCombatStateComponent())
		{
			CombatState->OnPerilousTelegraph.RemoveDynamic(this, &UAshboundHUDWidget::HandlePerilousTelegraph);
			CombatState->OnIncomingAttackTelegraph.RemoveDynamic(this, &UAshboundHUDWidget::HandleIncomingAttackTelegraph);
		}
	}
	if (BoundBossActor.IsValid())
	{
		if (UPostureComponent* BossPosture = BoundBossActor->FindComponentByClass<UPostureComponent>())
		{
			BossPosture->OnActorDied.RemoveDynamic(this, &UAshboundHUDWidget::HandleBossDefeated);
		}
	}
	AshboundHUDStyle::GCineSavedFades.Remove(this);
	ResetRuntimeCaches();
	Super::NativeDestruct();
}

void UAshboundHUDWidget::CacheAndBindPlayer()
{
	if (bDestroyed) { return; }
	AAshboundCharacter* OwningChar = Cast<AAshboundCharacter>(GetOwningPlayerPawn());
	if (CachedPlayer.Get() != OwningChar)
	{
		if (CachedPlayer.IsValid() && CachedPlayer->GetCombatStateComponent())
		{
			CachedPlayer->GetCombatStateComponent()->OnPerilousTelegraph.RemoveDynamic(this, &UAshboundHUDWidget::HandlePerilousTelegraph);
			CachedPlayer->GetCombatStateComponent()->OnIncomingAttackTelegraph.RemoveDynamic(this, &UAshboundHUDWidget::HandleIncomingAttackTelegraph);
		}
		CachedPlayer = OwningChar;
		CachedProsthetic = OwningChar ? OwningChar->FindComponentByClass<UProstheticComponent>() : nullptr;
		bPlayerTrailInitialized = false;
		bWeaponIconDirty = true;
		bToolTextDirty = true;
		LastAshShown = -1;
		LastLevelShown = -1;
		LastFlaskShown = -1;
		LastToolCountShown = -1;
		PerilousHideWorldTime = 0.0;
		ParryCueStartWorldTime = 0.0;
		ParryCueEndWorldTime = 0.0;
		bParryCueActive = false;
		ParryCueAttacker.Reset();
		BaseIncomingLabel.Reset();
		if (PerilousKanjiBanner) { PerilousKanjiBanner->SetVisibility(ESlateVisibility::Collapsed); }
	}
	if (CachedPlayer.IsValid() && CachedPlayer->GetCombatStateComponent())
	{
		CachedPlayer->GetCombatStateComponent()->OnPerilousTelegraph.AddUniqueDynamic(this, &UAshboundHUDWidget::HandlePerilousTelegraph);
		CachedPlayer->GetCombatStateComponent()->OnIncomingAttackTelegraph.AddUniqueDynamic(this, &UAshboundHUDWidget::HandleIncomingAttackTelegraph);
	}
	if (!CachedArenaGate.IsValid())
	{
		if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
		{
			CachedArenaGate = Reg->GetArenaGate();
		}
	}
	AActor* GateBoss = CachedArenaGate.IsValid() ? CachedArenaGate->LinkedBoss.Get() : nullptr;
	if (BoundBossActor.Get() != GateBoss)
	{
		if (BoundBossActor.IsValid())
		{
			if (UPostureComponent* OldPosture = BoundBossActor->FindComponentByClass<UPostureComponent>())
			{
				OldPosture->OnActorDied.RemoveDynamic(this, &UAshboundHUDWidget::HandleBossDefeated);
			}
		}
		BoundBossActor = GateBoss;
		if (BoundBossActor.IsValid())
		{
			if (UPostureComponent* BossPosture = BoundBossActor->FindComponentByClass<UPostureComponent>())
			{
				BossPosture->OnActorDied.AddUniqueDynamic(this, &UAshboundHUDWidget::HandleBossDefeated);
			}
		}
	}
}

void UAshboundHUDWidget::HandleBossDefeated(AActor* DeadBoss)
{
	if (!DeadBoss || DeadBoss != BoundBossActor.Get()) { return; }
	if (VictoryBannerText && GetWorld())
	{
		const UCombatStateComponent* CombatState = CachedPlayer.IsValid() ? CachedPlayer->GetCombatStateComponent() : nullptr;
		const bool bSekiro = CombatState && CombatState->bEnableSekiroDeflect;
		VictoryBannerText->SetText(FText::FromString(bSekiro ? TEXT("IMMORTALITY SEVERED\nSHINOBI EXECUTION") : TEXT("DEMIGOD FELLED")));
		VictoryBannerText->SetVisibility(ESlateVisibility::HitTestInvisible);
		VictoryHideWorldTime = GetWorld()->GetTimeSeconds() + 4.5;
	}
}

void UAshboundHUDWidget::HandlePerilousTelegraph(EPerilousType PerilousType, AActor* SourceActor)
{
	if (!PerilousKanjiBanner || !GetWorld()) { return; }
	if (CachedPlayer.IsValid())
	{
		if (const UPostureComponent* PlayerPosture = CachedPlayer->GetPostureComponent(); PlayerPosture && !PlayerPosture->IsAlive())
		{
			bParryCueActive = false;
			ParryCueAttacker.Reset();
			return;
		}
	}
	FString Label;
	switch (PerilousType)
	{
	case EPerilousType::Thrust:
	{
		const UCombatStateComponent* CombatState = CachedPlayer.IsValid() ? CachedPlayer->GetCombatStateComponent() : nullptr;
		Label = (CombatState && CombatState->bEnableSekiroDeflect)
			? TEXT("PERILOUS THRUST  -  [RMB] DEFLECT / [SHIFT] DODGE")
			: TEXT("HEAVY THRUST  -  [SHIFT] DODGE ROLL");
		break;
	}
	case EPerilousType::Sweep:
		Label = TEXT("PERILOUS SWEEP  -  [SPACE] JUMP");
		break;
	default:
		return;
	}
	BaseIncomingLabel = Label;
	bParryCueActive = false;
	ParryCueAttacker.Reset();
	if (UTextBlock* BannerText = Cast<UTextBlock>(PerilousKanjiBanner))
	{
		BannerText->SetText(FText::FromString(Label));
		BannerText->SetColorAndOpacity(FSlateColor(FLinearColor(0.98f, 0.14f, 0.12f, 1.0f)));
	}
	PerilousKanjiBanner->SetVisibility(ESlateVisibility::HitTestInvisible);
	PerilousHideWorldTime = GetWorld()->GetTimeSeconds() + 0.90;
}

void UAshboundHUDWidget::HandleIncomingAttackTelegraph(AActor* Attacker, FName AttackId, EPerilousType PerilousType, float StartupSec)
{
	if (!GetWorld() || PerilousType != EPerilousType::None) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	const double Startup = FMath::Max(0.0, static_cast<double>(StartupSec));
	BaseIncomingLabel.Reset();
	bParryCueActive = Startup > 0.03;
	if (bParryCueActive)
	{
		ParryCueAttacker = Attacker;
		ParryCueStartWorldTime = Now + FMath::Max(0.0, Startup - 0.24);
		ParryCueEndWorldTime = Now + Startup + 0.08;
	}
	else
	{
		ParryCueAttacker.Reset();
		ParryCueStartWorldTime = 0.0;
		ParryCueEndWorldTime = 0.0;
	}
}

void UAshboundHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bDestroyed || bCinematicHidden) { return; }

	CacheAndBindPlayer();
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	// Independent expiry guards so timers never stick when targets leave screen
	if (bParryCueActive && Now > ParryCueEndWorldTime)
	{
		bParryCueActive = false;
		ParryCueAttacker.Reset();
	}
	if (PerilousKanjiBanner && PerilousKanjiBanner->GetVisibility() != ESlateVisibility::Collapsed && Now >= PerilousHideWorldTime)
	{
		PerilousKanjiBanner->SetVisibility(ESlateVisibility::Collapsed);
		BaseIncomingLabel.Reset();
	}
	if (VictoryBannerText && VictoryBannerText->GetVisibility() != ESlateVisibility::Collapsed && Now >= VictoryHideWorldTime)
	{
		VictoryBannerText->SetVisibility(ESlateVisibility::Collapsed);
	}
	// Smooth fade on centered area-title / world notice banner
	if (WorldNoticeRoot)
	{
		const bool bShouldShow = bWorldNoticeVisible && !bCinematicHidden;
		const float TargetOp = bShouldShow ? 1.0f : 0.0f;
		const float CurOp = WorldNoticeRoot->GetRenderOpacity();
		const float NewOp = FMath::FInterpTo(CurOp, TargetOp, InDeltaTime, bShouldShow ? 3.2f : 2.0f);
		WorldNoticeRoot->SetRenderOpacity(NewOp);
		if (bShouldShow || NewOp > 0.02f)
		{
			WorldNoticeRoot->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			WorldNoticeRoot->SetRenderOpacity(0.0f);
			WorldNoticeRoot->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (!CachedPlayer.IsValid()) { return; }

	// 1. TOP-LEFT PLAYER VITALS + LEVEL CREST
	if (LevelCrestText)
	{
		const int32 Lvl = CachedPlayer->GetCharacterLevel();
		if (Lvl != LastLevelShown)
		{
			LastLevelShown = Lvl;
			LevelCrestText->SetText(FText::AsNumber(Lvl));
		}
	}
	if (OrnateHPSizeBox)
	{
		OrnateHPSizeBox->SetWidthOverride(FMath::Clamp(340.0f + (CachedPlayer->GetVigorLevel() - 1) * 14.0f, 340.0f, 520.0f));
	}
	if (OrnateStamSizeBox)
	{
		OrnateStamSizeBox->SetWidthOverride(FMath::Clamp(265.0f + (CachedPlayer->GetEnduranceLevel() - 1) * 10.0f, 265.0f, 420.0f));
	}

	if (const UPostureComponent* PlayerPosture = CachedPlayer->GetPostureComponent())
	{
		const float HPct = (PlayerPosture->MaxHealth > 0.0f) ? FMath::Clamp(PlayerPosture->GetHealth() / PlayerPosture->MaxHealth, 0.0f, 1.0f) : 0.0f;
		const UCombatStateComponent* CombatState = CachedPlayer->GetCombatStateComponent();
		const bool bStaminaMode = CombatState && !CombatState->bEnableSekiroDeflect;
		const float SecPct = bStaminaMode
			? ((PlayerPosture->MaxStamina > 0.0f) ? FMath::Clamp(PlayerPosture->GetStamina() / PlayerPosture->MaxStamina, 0.0f, 1.0f) : 0.0f)
			: ((PlayerPosture->MaxPosture > 0.0f) ? FMath::Clamp(PlayerPosture->GetPosture() / PlayerPosture->MaxPosture, 0.0f, 1.0f) : 0.0f);

		if (!bPlayerTrailInitialized)
		{
			bPlayerTrailInitialized = true;
			bLastStaminaMode = bStaminaMode;
			PlayerTrailPercent = HPct;
			PlayerStamTrailPercent = SecPct;
		}
		else
		{
			PlayerTrailPercent = (HPct > PlayerTrailPercent) ? HPct : FMath::Clamp(FMath::FInterpTo(PlayerTrailPercent, HPct, InDeltaTime, 1.6f), 0.0f, 1.0f);
			if (bLastStaminaMode != bStaminaMode)
			{
				bLastStaminaMode = bStaminaMode;
				PlayerStamTrailPercent = SecPct;
			}
			else
			{
				PlayerStamTrailPercent = (SecPct > PlayerStamTrailPercent) ? SecPct : FMath::Clamp(FMath::FInterpTo(PlayerStamTrailPercent, SecPct, InDeltaTime, 2.8f), 0.0f, 1.0f);
			}
		}
		if (OrnateHPBar) { OrnateHPBar->SetPercent(HPct); }
		if (OrnateHPTrailBar) { OrnateHPTrailBar->SetPercent(PlayerTrailPercent); }
		if (OrnateStamBar)
		{
			OrnateStamBar->SetPercent(SecPct);
			if (bStaminaMode)
			{
				OrnateStamBar->SetFillColorAndOpacity(AshboundHUDStyle::EmeraldFill);
			}
			else
			{
				const float Pulse = (SecPct >= 0.72f) ? (0.85f + 0.15f * FMath::Sin(static_cast<float>(Now) * 14.0f)) : 1.0f;
				const FLinearColor BarCol = FMath::Lerp(FLinearColor(0.95f, 0.68f, 0.14f, 1.0f), FLinearColor(1.0f, 0.14f, 0.08f, 1.0f), FMath::Pow(SecPct, 1.4f)) * FLinearColor(Pulse, Pulse, Pulse, 1.0f);
				OrnateStamBar->SetFillColorAndOpacity(BarCol);
			}
		}
		if (OrnateStamTrailBar) { OrnateStamTrailBar->SetPercent(bStaminaMode ? PlayerStamTrailPercent : 0.0f); }

		if (ScreenFadeOverlay)
		{
			const bool bDeadFade = !PlayerPosture->IsAlive();
			const bool bVictoryFade = VictoryBannerText && VictoryBannerText->GetVisibility() != ESlateVisibility::Collapsed;
			const bool bLowHP = !bDeadFade && !bVictoryFade && HPct < 0.28f;
			const float LowHpPulse = bLowHP ? (0.06f + 0.06f * (0.5f + 0.5f * FMath::Sin(static_cast<float>(Now) * 5.2f))) : 0.0f;
			const float TargetAlpha = bDeadFade ? 0.42f : (bVictoryFade ? 0.24f : LowHpPulse);
			ScreenFadeAlpha = FMath::FInterpTo(ScreenFadeAlpha, TargetAlpha, InDeltaTime, bLowHP ? 6.0f : 2.2f);
			// Dark obsidian-charcoal vignette during victory so DEMIGOD FELLED gold lettering gleams sharply (no muddy yellow haze!).
			const FLinearColor Tint = bVictoryFade ? FLinearColor(0.015f, 0.012f, 0.010f, ScreenFadeAlpha) : FLinearColor(0.26f, 0.015f, 0.015f, ScreenFadeAlpha);
			ScreenFadeOverlay->SetBrushColor(Tint);
		}

		const int32 Flasks = PlayerPosture->GetRemainingGourdCharges();
		if (QuickFlaskCountText && Flasks != LastFlaskShown)
		{
			LastFlaskShown = Flasks;
			QuickFlaskCountText->SetText(FText::AsNumber(Flasks));
		}
	}

	// Equipped relic badge (subtle replacement for removed floating capsule mesh)
	if (RelicBadgeRoot && RelicBadgeText)
	{
		const EAshboundRelic CurRelic = CachedPlayer->GetWorldRelic();
		if (!bRelicShownInitialized || CurRelic != LastRelicShown)
		{
			bRelicShownInitialized = true;
			LastRelicShown = CurRelic;
			FString Label;
			switch (CurRelic)
			{
			case EAshboundRelic::RootSeed:   Label = TEXT("\u2022 RELIC: ROOT SEED  (+20 HP)"); break;
			case EAshboundRelic::EmberSeal:  Label = TEXT("\u2022 RELIC: EMBER SEAL  (+18 STA)"); break;
			case EAshboundRelic::HollowLens: Label = TEXT("\u2022 RELIC: HOLLOW LENS  (+15% REGEN)"); break;
			default: break;
			}
			RelicBadgeText->SetText(FText::FromString(Label));
			RelicBadgeRoot->SetVisibility(!Label.IsEmpty() && !bCinematicHidden ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}

	// 2. BOTTOM-LEFT QUICK-SLOTS (Weapon Icon + Label + Tool)
	if (ActiveWeaponIconImg || ActiveWeaponNameText)
	{
		const EPlayerWeaponType W = CachedPlayer->GetEquippedWeapon();
		if (bWeaponIconDirty || W != LastShownWeapon)
		{
			LastShownWeapon = W;
			bWeaponIconDirty = false;
			UTexture2D* Tex = (W == EPlayerWeaponType::WarHammer) ? IconHammerTex.Get()
				: ((W == EPlayerWeaponType::BattleAxe) ? IconAxeTex.Get() : IconSwordTex.Get());
			if (ActiveWeaponIconImg)
			{
				if (Tex)
				{
					FSlateBrush Brush;
					Brush.SetResourceObject(Tex);
					Brush.ImageSize = FVector2D(52.0f, 52.0f);
					Brush.DrawAs = ESlateBrushDrawType::Image;
					Brush.TintColor = FSlateColor(FLinearColor::White);
					ActiveWeaponIconImg->SetBrush(Brush);
					ActiveWeaponIconImg->SetVisibility(ESlateVisibility::HitTestInvisible);
				}
				else
				{
					ActiveWeaponIconImg->SetVisibility(ESlateVisibility::Collapsed);
				}
			}
			if (ActiveWeaponNameText)
			{
				const TCHAR* WLbl = (W == EPlayerWeaponType::WarHammer) ? TEXT("HAMMER")
					: ((W == EPlayerWeaponType::BattleAxe) ? TEXT("AXE") : TEXT("SWORD"));
				ActiveWeaponNameText->SetText(FText::FromString(WLbl));
			}
		}
	}
	if (const UProstheticComponent* Prosthetic = CachedProsthetic.Get())
	{
		const int32 Emblems = Prosthetic->GetRemainingEmblems();
		if (QuickToolCountText && Emblems != LastToolCountShown)
		{
			LastToolCountShown = Emblems;
			QuickToolCountText->SetText(FText::AsNumber(Emblems));
		}
		if (QuickToolNameText && (bToolTextDirty || Prosthetic->ActiveProsthetic != LastToolTypeShown))
		{
			bToolTextDirty = false;
			LastToolTypeShown = Prosthetic->ActiveProsthetic;
			const TCHAR* ToolName = TEXT("KUNAI [X]");
			switch (LastToolTypeShown)
			{
			case EProstheticType::ShinobiFirecracker: ToolName = TEXT("CRACKER [X]"); break;
			case EProstheticType::FlameVent:          ToolName = TEXT("FLAME [X]"); break;
			default: break;
			}
			QuickToolNameText->SetText(FText::FromString(ToolName));
		}
	}

	// 3. BOTTOM-RIGHT ASH COUNTER + POPUP (cleared cleanly when faded!)
	const int32 CurAsh = CachedPlayer->GetAshRunes();
	if (AshCounterText && CurAsh != LastAshShown)
	{
		LastAshShown = CurAsh;
		AshCounterText->SetText(FText::FromString(FString::Printf(TEXT("ASH  %d"), CurAsh)));
	}
	if (AshGainPopupText)
	{
		float Alpha = 0.0f;
		const int32 Gain = CachedPlayer->GetRecentAshGain(Alpha);
		if (Gain > 0 && Alpha > 0.01f)
		{
			AshGainPopupText->SetText(FText::FromString(FString::Printf(TEXT("+%d"), Gain)));
			AshGainPopupText->SetColorAndOpacity(FSlateColor(FLinearColor(0.96f, 0.82f, 0.42f, Alpha)));
		}
		else
		{
			AshGainPopupText->SetText(FText::GetEmpty());
			AshGainPopupText->SetColorAndOpacity(FSlateColor(FLinearColor(0.96f, 0.82f, 0.42f, 0.0f)));
		}
	}

	// 4. TOP-CENTER ORNATE TARGET / BOSS BAR
	const UPostureComponent* PlayerPostureCheck = CachedPlayer->GetPostureComponent();
	const bool bPlayerAliveHUD = !PlayerPostureCheck || PlayerPostureCheck->IsAlive();
	AActor* Target = CachedPlayer->GetLockedTarget();
	if (!Target && bPlayerAliveHUD)
	{
		if (CachedArenaGate.IsValid() && CachedArenaGate->IsEncounterActive() && CachedArenaGate->LinkedBoss && CachedPlayer->GetActorLocation().X > -50.0f)
		{
			Target = CachedArenaGate->LinkedBoss.Get();
		}
		else if (UWorld* World = GetWorld())
		{
			float BestDistSq = FMath::Square(3200.0f);
			const FVector PlayerLoc = CachedPlayer->GetActorLocation();
			for (TActorIterator<AAshboundBossCharacter> It(World); It; ++It)
			{
				AAshboundBossCharacter* Boss = *It;
				if (!IsValid(Boss)) { continue; }
				const UPostureComponent* BP = Boss->GetPostureComponent();
				if (!BP || !BP->IsAlive()) { continue; }
				const UCombatAIComponent* BAI = Boss->GetCombatAIComponent();
				if (!BAI || !BAI->HasEncounterStarted()) { continue; }
				const float DistSq = FVector::DistSquared(Boss->GetActorLocation(), PlayerLoc);
				if (DistSq <= BestDistSq)
				{
					BestDistSq = DistSq;
					Target = Boss;
				}
			}
			float BestCreatureDistSq = FMath::Square(3200.0f);
			for (TActorIterator<AAshboundCreatureBoss> It(World); It; ++It)
			{
				AAshboundCreatureBoss* CB = *It;
				if (!IsValid(CB) || !CB->bIsBoss || !CB->IsCreatureAlive() || !CB->IsEncounterActive()) { continue; }
				const float DistSq = FVector::DistSquared(CB->GetActorLocation(), PlayerLoc);
				if (DistSq <= BestCreatureDistSq && (!Target || DistSq < BestDistSq))
				{
					BestCreatureDistSq = DistSq;
					BestDistSq = DistSq;
					Target = CB;
				}
			}
		}
	}
	const UPostureComponent* TargetPosture = Target ? Target->FindComponentByClass<UPostureComponent>() : nullptr;
	const bool bHasTarget = TargetPosture && TargetPosture->IsAlive();

	if (TargetClusterRoot)
	{
		TargetClusterRoot->SetVisibility(bHasTarget ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (bHasTarget)
	{
		const float CurTHP = TargetPosture->GetHealth();
		const float TPct = (TargetPosture->MaxHealth > 0.0f) ? FMath::Clamp(CurTHP / TargetPosture->MaxHealth, 0.0f, 1.0f) : 0.0f;
		if (LastTargetActor.Get() != Target)
		{
			LastTargetActor = Target;
			TargetTrailPercent = TPct;
			LastTargetHealth = CurTHP;
			ComboDamageTally = 0.0f;
			ComboDamageFadeEndTime = 0.0;
		}
		else
		{
			TargetTrailPercent = (TPct > TargetTrailPercent) ? TPct : FMath::Clamp(FMath::FInterpTo(TargetTrailPercent, TPct, InDeltaTime, 1.4f), 0.0f, 1.0f);
			if (LastTargetHealth >= 0.0f && CurTHP < LastTargetHealth - 0.1f)
			{
				ComboDamageTally = (Now <= ComboDamageFadeEndTime) ? (ComboDamageTally + (LastTargetHealth - CurTHP)) : (LastTargetHealth - CurTHP);
				ComboDamageFadeEndTime = Now + 2.2;
			}
			LastTargetHealth = CurTHP;
		}
		if (OrnateTargetDamageText)
		{
			if (ComboDamageTally >= 1.0f && Now <= ComboDamageFadeEndTime)
			{
				const float DmgAlpha = FMath::Clamp(static_cast<float>((ComboDamageFadeEndTime - Now) / 0.8), 0.0f, 1.0f);
				OrnateTargetDamageText->SetText(FText::FromString(FString::Printf(TEXT("%d"), FMath::RoundToInt(ComboDamageTally))));
				OrnateTargetDamageText->SetColorAndOpacity(FSlateColor(FLinearColor(0.98f, 0.85f, 0.45f, DmgAlpha)));
			}
			else
			{
				ComboDamageTally = 0.0f;
				OrnateTargetDamageText->SetText(FText::GetEmpty());
			}
		}
		if (OrnateTargetHPBar) { OrnateTargetHPBar->SetPercent(TPct); }
		if (OrnateTargetHPTrailBar) { OrnateTargetHPTrailBar->SetPercent(TargetTrailPercent); }
		if (OrnateTargetPostureBar && TargetPosture->MaxPosture > 0.0f)
		{
			const float PPct = FMath::Clamp(TargetPosture->GetPosture() / TargetPosture->MaxPosture, 0.0f, 1.0f);
			OrnateTargetPostureBar->SetPercent(PPct);
			const float TPulse = (PPct >= 0.72f) ? (0.85f + 0.15f * FMath::Sin(static_cast<float>(Now) * 14.0f)) : 1.0f;
			const FLinearColor TBarCol = FMath::Lerp(FLinearColor(0.95f, 0.68f, 0.14f, 1.0f), FLinearColor(1.0f, 0.14f, 0.08f, 1.0f), FMath::Pow(PPct, 1.4f)) * FLinearColor(TPulse, TPulse, TPulse, 1.0f);
			OrnateTargetPostureBar->SetFillColorAndOpacity(TBarCol);
		}
		if (OrnateTargetPipsText)
		{
			const int32 Nodes = TargetPosture->GetRemainingDeathblowNodes();
			FString Pips;
			for (int32 i = 0; i < Nodes; ++i)
			{
				if (!Pips.IsEmpty()) { Pips += TEXT(" "); }
				Pips += TEXT("\u2020");
			}
			OrnateTargetPipsText->SetText(FText::FromString(Pips));
		}
		if (const AAshboundBossCharacter* BossChar = Cast<AAshboundBossCharacter>(Target))
		{
			// Full majestic wide ornate bar strictly for the BOSS!
			if (OrnateTargetHPSizeBox) { OrnateTargetHPSizeBox->SetWidthOverride(640.0f); OrnateTargetHPSizeBox->SetHeightOverride(16.0f); }
			if (OrnateTargetPostSizeBox) { OrnateTargetPostSizeBox->SetWidthOverride(440.0f); }
			if (OrnateTargetNameText)
			{
				const UCombatAIComponent* BossAI = BossChar->GetCombatAIComponent();
				const int32 Phase = BossAI ? BossAI->GetCurrentPhase() : 1;
				const FString NameText = (Phase >= 2)
					? FString::Printf(TEXT("%s  -  PHASE II"), *BossChar->BossDisplayName.ToString().ToUpper())
					: BossChar->BossDisplayName.ToString().ToUpper();
				OrnateTargetNameText->SetText(FText::FromString(NameText));
				OrnateTargetNameText->SetFont(AshboundHUDStyle::MakeFont(15, true));
			}
		}
		else if (const AAshboundCreatureBoss* CreatureBoss = Cast<AAshboundCreatureBoss>(Target))
		{
			if (CreatureBoss->bIsBoss)
			{
				if (OrnateTargetHPSizeBox) { OrnateTargetHPSizeBox->SetWidthOverride(640.0f); OrnateTargetHPSizeBox->SetHeightOverride(16.0f); }
				if (OrnateTargetPostSizeBox) { OrnateTargetPostSizeBox->SetWidthOverride(440.0f); }
				if (OrnateTargetNameText)
				{
					OrnateTargetNameText->SetText(FText::FromString(CreatureBoss->DisplayName.ToString().ToUpper()));
					OrnateTargetNameText->SetFont(AshboundHUDStyle::MakeFont(15, true));
				}
			}
			else
			{
				if (OrnateTargetHPSizeBox) { OrnateTargetHPSizeBox->SetWidthOverride(320.0f); OrnateTargetHPSizeBox->SetHeightOverride(11.0f); }
				if (OrnateTargetPostSizeBox) { OrnateTargetPostSizeBox->SetWidthOverride(220.0f); }
				if (OrnateTargetNameText)
				{
					OrnateTargetNameText->SetText(CreatureBoss->DisplayName);
					OrnateTargetNameText->SetFont(AshboundHUDStyle::MakeFont(12, true));
				}
			}
		}
		else
		{
			// Compact sleek duel bar for standard courtyard enemies (never mimics a boss bar!)
			if (OrnateTargetHPSizeBox) { OrnateTargetHPSizeBox->SetWidthOverride(320.0f); OrnateTargetHPSizeBox->SetHeightOverride(11.0f); }
			if (OrnateTargetPostSizeBox) { OrnateTargetPostSizeBox->SetWidthOverride(220.0f); }
			if (OrnateTargetNameText)
			{
				OrnateTargetNameText->SetText(FText::FromString(AshboundHUDStyle::GetReadableEnemyName(Target)));
				OrnateTargetNameText->SetFont(AshboundHUDStyle::MakeFont(12, true));
			}
		}
	}
	else
	{
		LastTargetActor.Reset();
		LastTargetHealth = -1.0f;
		ComboDamageTally = 0.0f;
		if (OrnateTargetDamageText) { OrnateTargetDamageText->SetText(FText::GetEmpty()); }
	}

	// 5. WORLD-SPACE LOCK-ON DIAMOND, MINI-BARS, GRAPPLE & PROMPTS
	APlayerController* PC = GetOwningPlayer();
	int32 VPW = 0, VPH = 0;
	if (PC) { PC->GetViewportSize(VPW, VPH); }
	const auto IsInViewport = [&](const FVector2D& Pos) { return VPW > 0 && VPH > 0 && Pos.X >= 0.0f && Pos.X <= VPW && Pos.Y >= 0.0f && Pos.Y <= VPH; };
	const auto IsInSafeViewport = [&](const FVector2D& Pos) { return VPW > 0 && VPH > 0 && Pos.X >= VPW * 0.14f && Pos.X <= VPW * 0.86f && Pos.Y >= VPH * 0.12f && Pos.Y <= VPH * 0.85f; };
	const float DPIScale = FMath::Max(0.25f, UWidgetLayoutLibrary::GetViewportScale(this));

	// Render mini HP/stance bars above up to 4 damaged non-locked living enemies (LoS traces throttled to 10 Hz).
	MiniBarLoSAccumulator += InDeltaTime;
	const bool bRefreshMiniBarLoS = MiniBarLoSAccumulator >= 0.10f;
	if (bRefreshMiniBarLoS)
	{
		MiniBarLoSAccumulator = 0.0f;
		for (auto It = MiniBarLoSCache.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid()) { It.RemoveCurrent(); }
		}
	}
	int32 MiniIdx = 0;
	if (PC && bPlayerAliveHUD && MiniBarRoots.Num() > 0)
	{
		if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(this))
		{
			TArray<AAshboundEnemy*> Enemies;
			Reg->GetRegisteredEnemies(Enemies);
			for (AAshboundEnemy* E : Enemies)
			{
				if (MiniIdx >= MiniBarRoots.Num()) break;
				if (!IsValid(E) || E == Target || Cast<AAshboundBossCharacter>(E)) continue;
				const UPostureComponent* EP = E->GetPostureComponent();
				if (!EP || !EP->IsAlive() || EP->MaxHealth <= 0.0f) continue;
				const float HPFrac = EP->GetHealth() / EP->MaxHealth;
				if (HPFrac >= 0.995f && EP->GetPosture() < 1.0f) continue;
				const FVector HeadWorld = E->GetActorLocation() + FVector(0.0f, 0.0f, 128.0f);
				bool bOccluded = false;
				bool* CachedOcc = MiniBarLoSCache.Find(E);
				if (bRefreshMiniBarLoS || !CachedOcc)
				{
					if (GetWorld() && PC->PlayerCameraManager)
					{
						FHitResult VisHit;
						FCollisionQueryParams VisParams(SCENE_QUERY_STAT(AshboundMiniBarLoS), false, CachedPlayer.Get());
						VisParams.AddIgnoredActor(E);
						bOccluded = GetWorld()->LineTraceSingleByChannel(VisHit, PC->PlayerCameraManager->GetCameraLocation(), HeadWorld, ECC_Visibility, VisParams);
					}
					MiniBarLoSCache.Add(E, bOccluded);
				}
				else
				{
					bOccluded = *CachedOcc;
				}
				FVector2D SPos = FVector2D::ZeroVector;
				if (!bOccluded && PC->ProjectWorldLocationToScreen(HeadWorld, SPos, true) && IsInViewport(SPos))
				{
					if (UCanvasPanelSlot* MSlot = Cast<UCanvasPanelSlot>(MiniBarRoots[MiniIdx]->Slot))
					{
						MSlot->SetPosition(SPos / DPIScale);
					}
					if (MiniBarHP.IsValidIndex(MiniIdx) && MiniBarHP[MiniIdx]) { MiniBarHP[MiniIdx]->SetPercent(FMath::Clamp(HPFrac, 0.0f, 1.0f)); }
					if (MiniBarPosture.IsValidIndex(MiniIdx) && MiniBarPosture[MiniIdx] && EP->MaxPosture > 0.0f)
					{
						MiniBarPosture[MiniIdx]->SetPercent(FMath::Clamp(EP->GetPosture() / EP->MaxPosture, 0.0f, 1.0f));
					}
					MiniBarRoots[MiniIdx]->SetVisibility(ESlateVisibility::HitTestInvisible);
					++MiniIdx;
				}
			}
		}
	}
	for (int32 i = MiniIdx; i < MiniBarRoots.Num(); ++i)
	{
		if (MiniBarRoots[i]) { MiniBarRoots[i]->SetVisibility(ESlateVisibility::Collapsed); }
	}

	if (LockOnReticle)
	{
		const AActor* Locked = CachedPlayer->GetLockedTarget();
		const UPostureComponent* LockedPosture = Locked ? Locked->FindComponentByClass<UPostureComponent>() : nullptr;
		const UCombatStateComponent* PlayerState = CachedPlayer->GetCombatStateComponent();
		const bool bInDeathblowHUD = PlayerState && PlayerState->IsPerformingDeathblow();
		FVector2D ScreenPos = FVector2D::ZeroVector;
		if (PC && bPlayerAliveHUD && !bInDeathblowHUD && Locked && LockedPosture && LockedPosture->IsAlive() &&
			PC->ProjectWorldLocationToScreen(Locked->GetActorLocation() + FVector(0.0f, 0.0f, 34.0f), ScreenPos, true) && IsInViewport(ScreenPos))
		{
			if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(LockOnReticle->Slot)) { CanvasSlot->SetPosition(ScreenPos / DPIScale); }
			const bool bBroken = LockedPosture->IsPostureBroken();
			const bool bSekiroDeflect = PlayerState && PlayerState->bEnableSekiroDeflect;
			const bool bParryFlash = bSekiroDeflect && bPlayerAliveHUD && bParryCueActive && (!ParryCueAttacker.IsValid() || ParryCueAttacker.Get() == Locked) && (Now >= ParryCueStartWorldTime && Now <= ParryCueEndWorldTime);
			// Keep the world reticle iconic (never duplicate "[CRITICAL]" text right behind center "CRITICAL [LMB]"!).
			const FString ReticleStr = bBroken
				? TEXT("\u00D7")
				: (bParryFlash ? TEXT("\u2021") : TEXT("\u2022"));
			const FLinearColor ReticleCol = bBroken
				? FLinearColor(0.98f, 0.14f, 0.12f, 1.0f)
				: (bParryFlash ? FLinearColor(1.0f, 0.85f, 0.15f, 1.0f) : FLinearColor(0.98f, 0.96f, 0.90f, 0.95f));
			LockOnReticle->SetText(FText::FromString(ReticleStr));
			LockOnReticle->SetColorAndOpacity(FSlateColor(ReticleCol));
			LockOnReticle->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			LockOnReticle->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (GrappleIndicatorText)
	{
		FVector2D GrappleScreenPos = FVector2D::ZeroVector;
		const UGrappleComponent* GrappleComp = CachedPlayer->FindComponentByClass<UGrappleComponent>();
		const bool bBossFightActive = CachedArenaGate.IsValid() && CachedArenaGate->IsEncounterActive();
		const AGrapplePoint* GrapplePt = (PC && bPlayerAliveHUD && !bBossFightActive && !CachedPlayer->GetLockedTarget() && GrappleComp && !GrappleComp->IsGrappling())
			? GrappleComp->FindBestGrapplePoint()
			: nullptr;
		if (PC && GrapplePt && PC->ProjectWorldLocationToScreen(GrapplePt->GetActorLocation(), GrappleScreenPos, true) && IsInSafeViewport(GrappleScreenPos))
		{
			if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(GrappleIndicatorText->Slot)) { CanvasSlot->SetPosition(GrappleScreenPos / DPIScale); }
			GrappleIndicatorText->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			GrappleIndicatorText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (DeathblowPrompt)
	{
		const UPostureComponent* PlayerPosture = CachedPlayer->GetPostureComponent();
		const UCombatStateComponent* PlayerStateDB = CachedPlayer->GetCombatStateComponent();
		const bool bInDeathblowHUD = PlayerStateDB && PlayerStateDB->IsPerformingDeathblow();
		const bool bPlayerDead = PlayerPosture && !PlayerPosture->IsAlive();
		if (bInDeathblowHUD)
		{
			DeathblowPrompt->SetVisibility(ESlateVisibility::Collapsed);
		}
		else if (bPlayerDead)
		{
			if (PerilousKanjiBanner) { PerilousKanjiBanner->SetVisibility(ESlateVisibility::Collapsed); }
			if (UTextBlock* PromptTextBlock = Cast<UTextBlock>(DeathblowPrompt))
			{
				const FString PromptText = (PlayerPosture->GetRemainingResurrectionNodes() > 0)
					? TEXT("YOU DIED  -  PRESS [E] TO RESURRECT")
					: TEXT("YOU DIED  -  PRESS [E] TO RESPAWN AT GRACE");
				PromptTextBlock->SetText(FText::FromString(PromptText));
			}
			DeathblowPrompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else if (bHasTarget && TargetPosture->IsPostureBroken())
		{
			if (UTextBlock* PromptTextBlock = Cast<UTextBlock>(DeathblowPrompt))
			{
				const UCombatStateComponent* CombatState = CachedPlayer->GetCombatStateComponent();
				const bool bSekiro = CombatState && CombatState->bEnableSekiroDeflect;
				PromptTextBlock->SetText(FText::FromString(bSekiro ? TEXT("DEATHBLOW [LMB]") : TEXT("CRITICAL [LMB]")));
			}
			DeathblowPrompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			DeathblowPrompt->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}
