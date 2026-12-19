#include "UI/AshboundHUDWidget.h"
#include "AshboundCharacter.h"
#include "AI/AshboundBossCharacter.h"
#include "AI/CombatAIComponent.h"
#include "World/BossArenaGate.h"
#include "World/GrapplePoint.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Components/ProstheticComponent.h"
#include "Components/GrappleComponent.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

void UAshboundHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	SetVisibility(ESlateVisibility::HitTestInvisible);
	if (PerilousKanjiBanner)
	{
		PerilousKanjiBanner->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (DeathblowPrompt)
	{
		DeathblowPrompt->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (LockOnReticle)
	{
		LockOnReticle->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (GrappleIndicatorText)
	{
		GrappleIndicatorText->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (VictoryBannerText)
	{
		VictoryBannerText->SetVisibility(ESlateVisibility::Collapsed);
	}

	PerilousHideWorldTime = 0.0;
	ParryCueStartWorldTime = 0.0;
	ParryCueEndWorldTime = 0.0;
	VictoryHideWorldTime = 0.0;
	bParryCueActive = false;
	ParryCueAttacker.Reset();
	BaseIncomingLabel.Reset();

	// Inject Elden Ring-style delayed white/amber "ghost damage trail" bars right behind Player & Boss HP bars!
	auto SpawnTrailBehind = [this](UProgressBar* PrimaryBar, const TCHAR* Name) -> UProgressBar*
	{
		if (!PrimaryBar || !WidgetTree)
		{
			return nullptr;
		}
		UCanvasPanel* ParentCanvas = Cast<UCanvasPanel>(PrimaryBar->GetParent());
		UCanvasPanelSlot* SrcSlot = Cast<UCanvasPanelSlot>(PrimaryBar->Slot);
		if (!ParentCanvas || !SrcSlot)
		{
			return nullptr;
		}
		UProgressBar* Trail = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), Name);
		Trail->SetPercent(1.0f);
		Trail->SetFillColorAndOpacity(FLinearColor(0.95f, 0.85f, 0.62f, 0.88f));
		Trail->SetVisibility(PrimaryBar->GetVisibility());
		if (UCanvasPanelSlot* TrailSlot = ParentCanvas->AddChildToCanvas(Trail))
		{
			TrailSlot->SetLayout(SrcSlot->GetLayout());
			TrailSlot->SetZOrder(SrcSlot->GetZOrder() - 1);
		}
		return Trail;
	};
	if (!PlayerDamageTrailBar)
	{
		PlayerDamageTrailBar = SpawnTrailBehind(PlayerHealthBar, TEXT("PlayerDamageTrailBar"));
	}
	if (!TargetDamageTrailBar)
	{
		TargetDamageTrailBar = SpawnTrailBehind(TargetHealthBar, TEXT("TargetDamageTrailBar"));
	}
	if (WidgetTree)
	{
		if (UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree->RootWidget))
		{
			if (!ScreenFadeOverlay)
			{
				ScreenFadeOverlay = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ScreenFadeOverlay"));
				ScreenFadeOverlay->SetBrushColor(FLinearColor(0.08f, 0.01f, 0.01f, 0.0f));
				ScreenFadeOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
				if (UCanvasPanelSlot* FadeSlot = RootCanvas->AddChildToCanvas(ScreenFadeOverlay))
				{
					FadeSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
					FadeSlot->SetOffsets(FMargin(0.0f));
					FadeSlot->SetZOrder(5);
				}
			}

			// Hide legacy debug-style bottom text bar & raw text counters — replace with Elden Ring minimal quick-slots!
			if (ControlsLegendText) { ControlsLegendText->SetVisibility(ESlateVisibility::Collapsed); }
			if (EmblemCountText) { EmblemCountText->SetVisibility(ESlateVisibility::Collapsed); }
			if (GourdCountText) { GourdCountText->SetVisibility(ESlateVisibility::Collapsed); }

			if (!IconSwordTex) { IconSwordTex = Cast<UTexture2D>(FSoftObjectPath(TEXT("/Game/Ashbound/UI/Icons/T_Icon_Sword.T_Icon_Sword")).TryLoad()); }
			if (!IconHammerTex) { IconHammerTex = Cast<UTexture2D>(FSoftObjectPath(TEXT("/Game/Ashbound/UI/Icons/T_Icon_WarHammer.T_Icon_WarHammer")).TryLoad()); }
			if (!IconAxeTex) { IconAxeTex = Cast<UTexture2D>(FSoftObjectPath(TEXT("/Game/Ashbound/UI/Icons/T_Icon_Axe.T_Icon_Axe")).TryLoad()); }

			if (!ActiveWeaponIconImg)
			{
				auto MakeSlotCard = [&](const TCHAR* Name, float Size, UWidget* Inner, FLinearColor BgCol) -> UBorder*
				{
					UBorder* Outer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("%s_Frame"), Name));
					Outer->SetBrushColor(FLinearColor(0.76f, 0.60f, 0.30f, 0.90f));
					Outer->SetPadding(FMargin(1.5f));
					UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("%s_Bg"), Name));
					Card->SetBrushColor(BgCol);
					Card->SetPadding(FMargin(4.0f));
					Card->SetHorizontalAlignment(HAlign_Center);
					Card->SetVerticalAlignment(VAlign_Center);
					if (Inner) { Card->SetContent(Inner); }
					USizeBox* Sizer = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), *FString::Printf(TEXT("%s_Sz"), Name));
					Sizer->SetWidthOverride(Size);
					Sizer->SetHeightOverride(Size);
					Sizer->SetContent(Card);
					Outer->SetContent(Sizer);
					return Outer;
				};

				UHorizontalBox* SlotsRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ER_QuickSlots"));
				// 1. Active Weapon Icon Square
				ActiveWeaponIconImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ER_WeaponIcon"));
				ActiveWeaponIconImg->SetBrushSize(FVector2D(46.0f, 46.0f));
				if (IconSwordTex) { ActiveWeaponIconImg->SetBrushFromTexture(IconSwordTex, false); }
				SlotsRow->AddChildToHorizontalBox(MakeSlotCard(TEXT("Wpn"), 56.0f, ActiveWeaponIconImg, FLinearColor(0.05f, 0.045f, 0.040f, 0.88f)))->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));

				// 2. Crimson Flask Square [R]
				UVerticalBox* FlaskBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ER_FlaskBox"));
				QuickFlaskCountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_FlaskCount"));
				QuickFlaskCountText->SetText(FText::FromString(TEXT("3")));
				QuickFlaskCountText->SetColorAndOpacity(FSlateColor(FLinearColor(0.98f, 0.90f, 0.72f, 1.0f)));
				QuickFlaskCountText->SetJustification(ETextJustify::Center);
				UTextBlock* FlaskLbl = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_FlaskLbl"));
				FlaskLbl->SetText(FText::FromString(TEXT("FLASK [R]")));
				FlaskLbl->SetFont(FSlateFontInfo(FlaskLbl->GetFont().FontObject, 8, TEXT("Bold")));
				FlaskLbl->SetColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.42f, 0.34f, 0.95f)));
				FlaskLbl->SetJustification(ETextJustify::Center);
				FlaskBox->AddChildToVerticalBox(QuickFlaskCountText);
				FlaskBox->AddChildToVerticalBox(FlaskLbl);
				SlotsRow->AddChildToHorizontalBox(MakeSlotCard(TEXT("Flk"), 56.0f, FlaskBox, FLinearColor(0.11f, 0.04f, 0.04f, 0.88f)))->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));

				// 3. Tool Slot [F / Tab]
				UVerticalBox* ToolBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ER_ToolBox"));
				QuickToolCountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_ToolCount"));
				QuickToolCountText->SetText(FText::FromString(TEXT("15")));
				QuickToolCountText->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.92f, 0.86f, 1.0f)));
				QuickToolCountText->SetJustification(ETextJustify::Center);
				QuickToolNameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_ToolName"));
				QuickToolNameText->SetText(FText::FromString(TEXT("KUNAI")));
				QuickToolNameText->SetFont(FSlateFontInfo(QuickToolNameText->GetFont().FontObject, 8, TEXT("Bold")));
				QuickToolNameText->SetColorAndOpacity(FSlateColor(FLinearColor(0.84f, 0.70f, 0.42f, 0.95f)));
				QuickToolNameText->SetJustification(ETextJustify::Center);
				ToolBox->AddChildToVerticalBox(QuickToolCountText);
				ToolBox->AddChildToVerticalBox(QuickToolNameText);
				SlotsRow->AddChildToHorizontalBox(MakeSlotCard(TEXT("Tol"), 56.0f, ToolBox, FLinearColor(0.05f, 0.05f, 0.058f, 0.88f)));

				if (UCanvasPanelSlot* QSlot = RootCanvas->AddChildToCanvas(SlotsRow))
				{
					QSlot->SetAnchors(FAnchors(0.0f, 1.0f, 0.0f, 1.0f));
					QSlot->SetAlignment(FVector2D(0.0f, 1.0f));
					QSlot->SetPosition(FVector2D(28.0f, -26.0f));
					QSlot->SetAutoSize(true);
					QSlot->SetZOrder(2);
				}

				// Bottom-right Ash/Runes ornate pill + floating gain popup + minimal muted hint
				UVerticalBox* RightStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ER_RightStack"));
				AshGainPopupText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_AshPopup"));
				AshGainPopupText->SetText(FText::GetEmpty());
				AshGainPopupText->SetFont(FSlateFontInfo(AshGainPopupText->GetFont().FontObject, 11, TEXT("Bold")));
				AshGainPopupText->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.80f, 0.40f, 0.0f)));
				AshGainPopupText->SetJustification(ETextJustify::Right);
				RightStack->AddChildToVerticalBox(AshGainPopupText)->SetPadding(FMargin(0.0f, 0.0f, 2.0f, 4.0f));

				UBorder* AshFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ER_AshFrame"));
				AshFrame->SetBrushColor(FLinearColor(0.76f, 0.60f, 0.30f, 0.85f));
				AshFrame->SetPadding(FMargin(1.5f));
				UBorder* AshBg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ER_AshBg"));
				AshBg->SetBrushColor(FLinearColor(0.045f, 0.040f, 0.038f, 0.90f));
				AshBg->SetPadding(FMargin(14.0f, 5.0f));
				AshCounterText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_AshCount"));
				AshCounterText->SetText(FText::FromString(TEXT("ASH  0")));
				AshCounterText->SetFont(FSlateFontInfo(AshCounterText->GetFont().FontObject, 12, TEXT("Bold")));
				AshCounterText->SetColorAndOpacity(FSlateColor(FLinearColor(0.96f, 0.90f, 0.72f, 1.0f)));
				AshCounterText->SetJustification(ETextJustify::Right);
				AshBg->SetContent(AshCounterText);
				AshFrame->SetContent(AshBg);
				RightStack->AddChildToVerticalBox(AshFrame);

				CompactHintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ER_Hint"));
				CompactHintText->SetText(FText::FromString(TEXT("[I] Gear   [E] Grace   [Esc] Menu")));
				CompactHintText->SetFont(FSlateFontInfo(CompactHintText->GetFont().FontObject, 9, TEXT("Regular")));
				CompactHintText->SetColorAndOpacity(FSlateColor(FLinearColor(0.80f, 0.76f, 0.70f, 0.68f)));
				CompactHintText->SetJustification(ETextJustify::Right);
				RightStack->AddChildToVerticalBox(CompactHintText)->SetPadding(FMargin(0.0f, 4.0f, 2.0f, 0.0f));

				if (UCanvasPanelSlot* RSlot = RootCanvas->AddChildToCanvas(RightStack))
				{
					RSlot->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
					RSlot->SetAlignment(FVector2D(1.0f, 1.0f));
					RSlot->SetPosition(FVector2D(-28.0f, -24.0f));
					RSlot->SetAutoSize(true);
					RSlot->SetZOrder(2);
				}
				bWeaponIconDirty = true;
			}
		}
	}
	CacheAndBindPlayer();
}

void UAshboundHUDWidget::NativeDestruct()
{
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
	Super::NativeDestruct();
}

void UAshboundHUDWidget::CacheAndBindPlayer()
{
	AAshboundCharacter* OwningChar = Cast<AAshboundCharacter>(GetOwningPlayerPawn());
	if (CachedPlayer.Get() != OwningChar)
	{
		if (CachedPlayer.IsValid() && CachedPlayer->GetCombatStateComponent())
		{
			CachedPlayer->GetCombatStateComponent()->OnPerilousTelegraph.RemoveDynamic(this, &UAshboundHUDWidget::HandlePerilousTelegraph);
			CachedPlayer->GetCombatStateComponent()->OnIncomingAttackTelegraph.RemoveDynamic(this, &UAshboundHUDWidget::HandleIncomingAttackTelegraph);
		}
		CachedPlayer = OwningChar;
		PerilousHideWorldTime = 0.0;
		ParryCueStartWorldTime = 0.0;
		ParryCueEndWorldTime = 0.0;
		bParryCueActive = false;
		ParryCueAttacker.Reset();
		BaseIncomingLabel.Reset();
		if (PerilousKanjiBanner)
		{
			PerilousKanjiBanner->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (CachedPlayer.IsValid() && CachedPlayer->GetCombatStateComponent())
	{
		CachedPlayer->GetCombatStateComponent()->OnPerilousTelegraph.AddUniqueDynamic(this, &UAshboundHUDWidget::HandlePerilousTelegraph);
		CachedPlayer->GetCombatStateComponent()->OnIncomingAttackTelegraph.AddUniqueDynamic(this, &UAshboundHUDWidget::HandleIncomingAttackTelegraph);
	}
	if (!CachedArenaGate.IsValid() && GetWorld())
	{
		CachedArenaGate = Cast<ABossArenaGate>(UGameplayStatics::GetActorOfClass(GetWorld(), ABossArenaGate::StaticClass()));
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
	if (!DeadBoss || DeadBoss != BoundBossActor.Get())
	{
		return;
	}
	if (VictoryBannerText && GetWorld())
	{
		const UCombatStateComponent* CombatState = CachedPlayer.IsValid() ? CachedPlayer->GetCombatStateComponent() : nullptr;
		const bool bSekiro = CombatState && CombatState->bEnableSekiroDeflect;
		VictoryBannerText->SetText(FText::FromString(bSekiro ? TEXT("IMMORTALITY SEVERED\nSHINOBI EXECUTION") : TEXT("DEMIGOD FELLED")));
		VictoryBannerText->SetVisibility(ESlateVisibility::HitTestInvisible);
		VictoryHideWorldTime = GetWorld()->GetTimeSeconds() + 4.5;
	}
	if (CachedPlayer.IsValid())
	{
		if (UPostureComponent* PlayerPosture = CachedPlayer->GetPostureComponent())
		{
			PlayerPosture->RestoreAll();
		}
		if (UProstheticComponent* Prosthetic = CachedPlayer->FindComponentByClass<UProstheticComponent>())
		{
			Prosthetic->RestoreEmblems();
		}
	}
}

void UAshboundHUDWidget::HandlePerilousTelegraph(EPerilousType PerilousType, AActor* SourceActor)
{
	if (!PerilousKanjiBanner || !GetWorld())
	{
		return;
	}
	if (CachedPlayer.IsValid())
	{
		if (const UPostureComponent* PlayerPosture = CachedPlayer->GetPostureComponent(); PlayerPosture && !PlayerPosture->IsAlive())
		{
			bParryCueActive = false;
			ParryCueAttacker.Reset();
			ParryCueStartWorldTime = 0.0;
			ParryCueEndWorldTime = 0.0;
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
	ParryCueStartWorldTime = 0.0;
	ParryCueEndWorldTime = 0.0;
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
	if (!GetWorld() || PerilousType != EPerilousType::None)
	{
		return;
	}

	// Diegetic Sekiro style: avoid noisy text banners on normal swings — drive the golden reticle cue cleanly instead.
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

	CacheAndBindPlayer();
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (PerilousKanjiBanner && PerilousKanjiBanner->GetVisibility() != ESlateVisibility::Collapsed && GetWorld())
	{
		if (Now >= PerilousHideWorldTime)
		{
			PerilousKanjiBanner->SetVisibility(ESlateVisibility::Collapsed);
			BaseIncomingLabel.Reset();
		}
	}
	if (VictoryBannerText && VictoryBannerText->GetVisibility() != ESlateVisibility::Collapsed && GetWorld() && GetWorld()->GetTimeSeconds() >= VictoryHideWorldTime)
	{
		VictoryBannerText->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (!CachedPlayer.IsValid())
	{
		return;
	}

	if (const UPostureComponent* PlayerPosture = CachedPlayer->GetPostureComponent())
	{
		if (PlayerHealthBar && PlayerPosture->MaxHealth > 0.0f)
		{
			const float Pct = FMath::Clamp(PlayerPosture->GetHealth() / PlayerPosture->MaxHealth, 0.0f, 1.0f);
			PlayerHealthBar->SetPercent(Pct);
			if (Pct > PlayerTrailPercent) { PlayerTrailPercent = Pct; }
			else { PlayerTrailPercent = FMath::FInterpTo(PlayerTrailPercent, Pct, InDeltaTime, 1.6f); }
			if (PlayerDamageTrailBar) { PlayerDamageTrailBar->SetPercent(PlayerTrailPercent); }
		}
		if (ScreenFadeOverlay)
		{
			const bool bDeadFade = !PlayerPosture->IsAlive();
			const bool bVictoryFade = VictoryBannerText && VictoryBannerText->GetVisibility() != ESlateVisibility::Collapsed;
			const float HpRatio = (PlayerPosture->MaxHealth > 0.0f) ? (PlayerPosture->GetHealth() / PlayerPosture->MaxHealth) : 1.0f;
			const bool bLowHP = !bDeadFade && !bVictoryFade && HpRatio < 0.28f;
			const float LowHpPulse = bLowHP ? (0.06f + 0.06f * (0.5f + 0.5f * FMath::Sin(static_cast<float>(Now) * 5.2f))) : 0.0f;
			const float TargetAlpha = bDeadFade ? 0.42f : (bVictoryFade ? 0.18f : LowHpPulse);
			ScreenFadeAlpha = FMath::FInterpTo(ScreenFadeAlpha, TargetAlpha, InDeltaTime, bLowHP ? 6.0f : 2.2f);
			const FLinearColor Tint = bVictoryFade ? FLinearColor(0.28f, 0.22f, 0.06f, ScreenFadeAlpha) : FLinearColor(0.26f, 0.015f, 0.015f, ScreenFadeAlpha);
			ScreenFadeOverlay->SetBrushColor(Tint);
		}
		if (PlayerPostureBar && PlayerPosture->MaxPosture > 0.0f)
		{
			const UCombatStateComponent* CombatState = CachedPlayer->GetCombatStateComponent();
			if (CombatState && !CombatState->bEnableSekiroDeflect && PlayerPosture->MaxStamina > 0.0f)
			{
				// Pure Elden Ring mode: Player bar renders Emerald Stamina instead of Sekiro Posture.
				const float SPct = FMath::Clamp(PlayerPosture->GetStamina() / PlayerPosture->MaxStamina, 0.0f, 1.0f);
				PlayerPostureBar->SetPercent(SPct);
				PlayerPostureBar->SetFillColorAndOpacity(FLinearColor(0.18f, 0.68f, 0.34f, 1.0f));
			}
			else
			{
				const float Pct = FMath::Clamp(PlayerPosture->GetPosture() / PlayerPosture->MaxPosture, 0.0f, 1.0f);
				PlayerPostureBar->SetPercent(Pct);
				const float Pulse = (Pct >= 0.72f) ? (0.85f + 0.15f * FMath::Sin(static_cast<float>(Now) * 14.0f)) : 1.0f;
				const FLinearColor BarCol = FMath::Lerp(FLinearColor(0.95f, 0.68f, 0.14f, 1.0f), FLinearColor(1.0f, 0.14f, 0.08f, 1.0f), FMath::Pow(Pct, 1.4f)) * FLinearColor(Pulse, Pulse, Pulse, 1.0f);
				PlayerPostureBar->SetFillColorAndOpacity(BarCol);
			}
		}
		if (QuickFlaskCountText)
		{
			QuickFlaskCountText->SetText(FText::AsNumber(PlayerPosture->GetRemainingGourdCharges()));
		}
		if (GourdCountText)
		{
			GourdCountText->SetText(FText::AsNumber(PlayerPosture->GetRemainingGourdCharges()));
		}
	}

	if (ActiveWeaponIconImg)
	{
		const EPlayerWeaponType W = CachedPlayer->GetEquippedWeapon();
		if (bWeaponIconDirty || W != LastShownWeapon)
		{
			LastShownWeapon = W;
			bWeaponIconDirty = false;
			UTexture2D* Tex = (W == EPlayerWeaponType::WarHammer) ? IconHammerTex.Get()
				: ((W == EPlayerWeaponType::BattleAxe) ? IconAxeTex.Get() : IconSwordTex.Get());
			if (Tex) { ActiveWeaponIconImg->SetBrushFromTexture(Tex, false); }
		}
	}
	if (AshCounterText)
	{
		AshCounterText->SetText(FText::FromString(FString::Printf(TEXT("ASH  %d"), CachedPlayer->GetAshRunes())));
	}
	if (AshGainPopupText)
	{
		float Alpha = 0.0f;
		const int32 Gain = CachedPlayer->GetRecentAshGain(Alpha);
		if (Gain > 0)
		{
			AshGainPopupText->SetText(FText::FromString(FString::Printf(TEXT("+%d"), Gain)));
			AshGainPopupText->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.80f, 0.40f, Alpha)));
		}
		else
		{
			AshGainPopupText->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.80f, 0.40f, 0.0f)));
		}
	}

	if (const UProstheticComponent* Prosthetic = CachedPlayer->FindComponentByClass<UProstheticComponent>())
	{
		const TCHAR* ToolName = TEXT("KUNAI");
		switch (Prosthetic->ActiveProsthetic)
		{
		case EProstheticType::ShinobiFirecracker: ToolName = TEXT("CRACKER"); break;
		case EProstheticType::FlameVent:          ToolName = TEXT("FLAME"); break;
		default: break;
		}
		if (QuickToolCountText) { QuickToolCountText->SetText(FText::AsNumber(Prosthetic->GetRemainingEmblems())); }
		if (QuickToolNameText) { QuickToolNameText->SetText(FText::FromString(ToolName)); }
		if (EmblemCountText) { EmblemCountText->SetText(FText::FromString(FString::Printf(TEXT("%d %s"), Prosthetic->GetRemainingEmblems(), ToolName))); }
	}

	if (ControlsLegendText)
	{
		const TCHAR* WeaponName = TEXT("Blade");
		switch (CachedPlayer->GetEquippedWeapon())
		{
		case EPlayerWeaponType::WarHammer: WeaponName = TEXT("Hammer"); break;
		case EPlayerWeaponType::BattleAxe: WeaponName = TEXT("Axe"); break;
		default: break;
		}
		const TCHAR* ArmorName = TEXT("Knight");
		switch (CachedPlayer->GetEquippedArmor())
		{
		case EPlayerArmorType::Dragonlord: ArmorName = TEXT("Dragonlord"); break;
		case EPlayerArmorType::Novaborn:   ArmorName = TEXT("Novaborn"); break;
		case EPlayerArmorType::WhiteTiger: ArmorName = TEXT("White Tiger"); break;
		default: break;
		}
		ControlsLegendText->SetText(FText::FromString(FString::Printf(
			TEXT("[%s | %s]  WASD Move | LMB Light | RMB Heavy/Charge | Shift Roll | Space Jump | R Flask | Q Lock | E Grace | I Inv | Esc Menu"),
			WeaponName, ArmorName)));
	}
	const UPostureComponent* PlayerPostureCheck = CachedPlayer->GetPostureComponent();
	const bool bPlayerAliveHUD = !PlayerPostureCheck || PlayerPostureCheck->IsAlive();
	const AActor* Target = CachedPlayer->GetLockedTarget();
	if (!Target && bPlayerAliveHUD && CachedArenaGate.IsValid() && CachedArenaGate->IsEncounterActive() && CachedArenaGate->LinkedBoss && CachedPlayer->GetActorLocation().X > -50.0f)
	{
		Target = CachedArenaGate->LinkedBoss.Get();
	}
	const UPostureComponent* TargetPosture = Target ? Target->FindComponentByClass<UPostureComponent>() : nullptr;
	const bool bHasTarget = TargetPosture && TargetPosture->IsAlive();

	if (TargetHealthBar)
	{
		TargetHealthBar->SetVisibility(bHasTarget ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (TargetDamageTrailBar)
		{
			TargetDamageTrailBar->SetVisibility(bHasTarget ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
		if (bHasTarget && TargetPosture->MaxHealth > 0.0f)
		{
			const float TPct = FMath::Clamp(TargetPosture->GetHealth() / TargetPosture->MaxHealth, 0.0f, 1.0f);
			TargetHealthBar->SetPercent(TPct);
			if (TPct > TargetTrailPercent) { TargetTrailPercent = TPct; }
			else { TargetTrailPercent = FMath::FInterpTo(TargetTrailPercent, TPct, InDeltaTime, 1.4f); }
			if (TargetDamageTrailBar) { TargetDamageTrailBar->SetPercent(TargetTrailPercent); }
		}
	}
	if (TargetPostureBar)
	{
		TargetPostureBar->SetVisibility(bHasTarget ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasTarget && TargetPosture->MaxPosture > 0.0f)
		{
			const float TPct = FMath::Clamp(TargetPosture->GetPosture() / TargetPosture->MaxPosture, 0.0f, 1.0f);
			TargetPostureBar->SetPercent(TPct);
			const float TPulse = (TPct >= 0.72f) ? (0.85f + 0.15f * FMath::Sin(static_cast<float>(Now) * 14.0f)) : 1.0f;
			const FLinearColor TBarCol = FMath::Lerp(FLinearColor(0.95f, 0.68f, 0.14f, 1.0f), FLinearColor(1.0f, 0.14f, 0.08f, 1.0f), FMath::Pow(TPct, 1.4f)) * FLinearColor(TPulse, TPulse, TPulse, 1.0f);
			TargetPostureBar->SetFillColorAndOpacity(TBarCol);
		}
	}
	if (TargetDeathblowPipsText)
	{
		TargetDeathblowPipsText->SetVisibility(bHasTarget ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasTarget)
		{
			const int32 Nodes = TargetPosture->GetRemainingDeathblowNodes();
			FString Pips;
			for (int32 i = 0; i < Nodes; ++i)
			{
				if (!Pips.IsEmpty())
				{
					Pips += TEXT(" ");
				}
				Pips += TEXT("\u25CF");
			}
			TargetDeathblowPipsText->SetText(FText::FromString(Pips.IsEmpty() ? TEXT("0") : Pips));
		}
	}
	if (BossNameplateText)
	{
		BossNameplateText->SetVisibility(bHasTarget ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasTarget)
		{
			if (const AAshboundBossCharacter* BossChar = Cast<AAshboundBossCharacter>(Target))
			{
				const UCombatAIComponent* BossAI = BossChar->GetCombatAIComponent();
				const int32 Phase = BossAI ? BossAI->GetCurrentPhase() : 1;
				const FString NameText = (Phase >= 2)
					? FString::Printf(TEXT("%s  -  PHASE II"), *BossChar->BossDisplayName.ToString().ToUpper())
					: BossChar->BossDisplayName.ToString().ToUpper();
				BossNameplateText->SetText(FText::FromString(NameText));
			}
			else
			{
				BossNameplateText->SetText(FText::FromString(TEXT("ASHEN SAMURAI")));
			}
		}
	}

	APlayerController* PC = GetOwningPlayer();
	int32 VPW = 0;
	int32 VPH = 0;
	if (PC)
	{
		PC->GetViewportSize(VPW, VPH);
	}
	const auto IsInViewport = [&](const FVector2D& Pos) -> bool
	{
		return VPW > 0 && VPH > 0 && Pos.X >= 0.0f && Pos.X <= static_cast<float>(VPW) && Pos.Y >= 0.0f && Pos.Y <= static_cast<float>(VPH);
	};
	const auto IsInSafeViewport = [&](const FVector2D& Pos) -> bool
	{
		return VPW > 0 && VPH > 0 &&
			Pos.X >= static_cast<float>(VPW) * 0.14f && Pos.X <= static_cast<float>(VPW) * 0.86f &&
			Pos.Y >= static_cast<float>(VPH) * 0.12f && Pos.Y <= static_cast<float>(VPH) * 0.85f;
	};
	const float DPIScale = FMath::Max(0.25f, UWidgetLayoutLibrary::GetViewportScale(this));
	if (LockOnReticle)
	{
		const AActor* Locked = CachedPlayer->GetLockedTarget();
		const UPostureComponent* LockedPosture = Locked ? Locked->FindComponentByClass<UPostureComponent>() : nullptr;
		const UCombatStateComponent* PlayerStateForRet = CachedPlayer->GetCombatStateComponent();
		const bool bInDeathblowHUD = PlayerStateForRet && PlayerStateForRet->IsPerformingDeathblow();
		FVector2D ScreenPos = FVector2D::ZeroVector;
		if (PC && bPlayerAliveHUD && !bInDeathblowHUD && Locked && LockedPosture && LockedPosture->IsAlive() &&
			PC->ProjectWorldLocationToScreen(Locked->GetActorLocation() + FVector(0.0f, 0.0f, 34.0f), ScreenPos, true) &&
			IsInViewport(ScreenPos))
		{
			if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(LockOnReticle->Slot))
			{
				CanvasSlot->SetPosition(ScreenPos / DPIScale);
			}
			const bool bBroken = LockedPosture->IsPostureBroken();
			const UCombatStateComponent* PlayerState = CachedPlayer->GetCombatStateComponent();
			const bool bSekiroDeflect = PlayerState && PlayerState->bEnableSekiroDeflect;
			const bool bParryFlash = bSekiroDeflect && bPlayerAliveHUD && bParryCueActive && (!ParryCueAttacker.IsValid() || ParryCueAttacker.Get() == Locked) && (Now >= ParryCueStartWorldTime && Now <= ParryCueEndWorldTime);
			if (bParryCueActive && Now > ParryCueEndWorldTime)
			{
				bParryCueActive = false;
				ParryCueAttacker.Reset();
			}
			const FString ReticleStr = bBroken
				? (bSekiroDeflect ? TEXT("[DEATHBLOW]") : TEXT("[CRITICAL]"))
				: (bParryFlash ? TEXT("\u25C8") : TEXT("\u25C6"));
			const FLinearColor ReticleCol = bBroken
				? FLinearColor(0.98f, 0.14f, 0.12f, 1.0f)
				: (bParryFlash ? FLinearColor(1.0f, 0.85f, 0.15f, 1.0f) : FLinearColor(0.98f, 0.98f, 0.98f, 0.95f));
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
			if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(GrappleIndicatorText->Slot))
			{
				CanvasSlot->SetPosition(GrappleScreenPos / DPIScale);
			}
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
			if (PerilousKanjiBanner)
			{
				PerilousKanjiBanner->SetVisibility(ESlateVisibility::Collapsed);
			}
			if (UTextBlock* PromptTextBlock = Cast<UTextBlock>(DeathblowPrompt))
			{
				const FString PromptText = (PlayerPosture->GetRemainingResurrectionNodes() > 0)
					? TEXT("YOU DIED  -  PRESS [E] TO RESURRECT")
					: TEXT("YOU DIED  -  PRESS [E] TO RESPAWN AT IDOL");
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
