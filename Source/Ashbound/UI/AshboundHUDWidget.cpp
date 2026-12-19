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
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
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
	if (!ScreenFadeOverlay && WidgetTree)
	{
		if (UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree->RootWidget))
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
			const float TargetAlpha = bDeadFade ? 0.42f : (bVictoryFade ? 0.18f : 0.0f);
			ScreenFadeAlpha = FMath::FInterpTo(ScreenFadeAlpha, TargetAlpha, InDeltaTime, 2.2f);
			const FLinearColor Tint = bVictoryFade ? FLinearColor(0.28f, 0.22f, 0.06f, ScreenFadeAlpha) : FLinearColor(0.14f, 0.01f, 0.01f, ScreenFadeAlpha);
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
		if (GourdCountText)
		{
			GourdCountText->SetText(FText::AsNumber(PlayerPosture->GetRemainingGourdCharges()));
		}
	}

	if (const UProstheticComponent* Prosthetic = CachedPlayer->FindComponentByClass<UProstheticComponent>())
	{
		if (EmblemCountText)
		{
			const TCHAR* ToolName = TEXT("SHURIKEN");
			switch (Prosthetic->ActiveProsthetic)
			{
			case EProstheticType::ShinobiFirecracker:
				ToolName = TEXT("FIRECRACKER");
				break;
			case EProstheticType::FlameVent:
				ToolName = TEXT("FLAME VENT");
				break;
			default:
				break;
			}
			const FString Label = FString::Printf(TEXT("%d  %s [X/Tab]"), Prosthetic->GetRemainingEmblems(), ToolName);
			EmblemCountText->SetText(FText::FromString(Label));
		}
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
				: (bParryFlash ? TEXT("(PARRY)") : TEXT("(+)"));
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
