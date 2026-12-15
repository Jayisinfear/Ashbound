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
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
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
	VictoryHideWorldTime = 0.0;
	CacheAndBindPlayer();
}

void UAshboundHUDWidget::NativeDestruct()
{
	if (CachedPlayer.IsValid())
	{
		if (UCombatStateComponent* CombatState = CachedPlayer->GetCombatStateComponent())
		{
			CombatState->OnPerilousTelegraph.RemoveDynamic(this, &UAshboundHUDWidget::HandlePerilousTelegraph);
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
		}
		CachedPlayer = OwningChar;
		PerilousHideWorldTime = 0.0;
		if (PerilousKanjiBanner)
		{
			PerilousKanjiBanner->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (CachedPlayer.IsValid() && CachedPlayer->GetCombatStateComponent())
	{
		CachedPlayer->GetCombatStateComponent()->OnPerilousTelegraph.AddUniqueDynamic(this, &UAshboundHUDWidget::HandlePerilousTelegraph);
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
		VictoryBannerText->SetText(FText::FromString(TEXT("IMMORTALITY SEVERED\nSHINOBI EXECUTION")));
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

	FString Label;
	switch (PerilousType)
	{
	case EPerilousType::Thrust:
		Label = TEXT("危  PERILOUS THRUST  [SHIFT] MIKIRI");
		break;
	case EPerilousType::Sweep:
		Label = TEXT("危  PERILOUS SWEEP  [SPACE] JUMP");
		break;
	default:
		return;
	}

	if (UTextBlock* KanjiText = Cast<UTextBlock>(PerilousKanjiBanner))
	{
		KanjiText->SetText(FText::FromString(Label));
	}
	PerilousKanjiBanner->SetVisibility(ESlateVisibility::HitTestInvisible);
	PerilousHideWorldTime = GetWorld()->GetTimeSeconds() + 0.85;
}

void UAshboundHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	CacheAndBindPlayer();
	if (PerilousKanjiBanner && PerilousKanjiBanner->GetVisibility() != ESlateVisibility::Collapsed && GetWorld() && GetWorld()->GetTimeSeconds() >= PerilousHideWorldTime)
	{
		PerilousKanjiBanner->SetVisibility(ESlateVisibility::Collapsed);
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
			PlayerHealthBar->SetPercent(FMath::Clamp(PlayerPosture->GetHealth() / PlayerPosture->MaxHealth, 0.0f, 1.0f));
		}
		if (PlayerPostureBar && PlayerPosture->MaxPosture > 0.0f)
		{
			PlayerPostureBar->SetPercent(FMath::Clamp(PlayerPosture->GetPosture() / PlayerPosture->MaxPosture, 0.0f, 1.0f));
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

	const AActor* Target = CachedPlayer->GetLockedTarget();
	if (!Target && CachedArenaGate.IsValid() && CachedArenaGate->IsEncounterActive() && CachedArenaGate->LinkedBoss)
	{
		Target = CachedArenaGate->LinkedBoss.Get();
	}
	const UPostureComponent* TargetPosture = Target ? Target->FindComponentByClass<UPostureComponent>() : nullptr;
	const bool bHasTarget = TargetPosture && TargetPosture->IsAlive();

	if (TargetHealthBar)
	{
		TargetHealthBar->SetVisibility(bHasTarget ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasTarget && TargetPosture->MaxHealth > 0.0f)
		{
			TargetHealthBar->SetPercent(FMath::Clamp(TargetPosture->GetHealth() / TargetPosture->MaxHealth, 0.0f, 1.0f));
		}
	}
	if (TargetPostureBar)
	{
		TargetPostureBar->SetVisibility(bHasTarget ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasTarget && TargetPosture->MaxPosture > 0.0f)
		{
			TargetPostureBar->SetPercent(FMath::Clamp(TargetPosture->GetPosture() / TargetPosture->MaxPosture, 0.0f, 1.0f));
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
				Pips += TEXT("◆");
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
					? FString::Printf(TEXT("%s  •  PHASE II"), *BossChar->BossDisplayName.ToString().ToUpper())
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
	const float DPIScale = FMath::Max(0.25f, UWidgetLayoutLibrary::GetViewportScale(this));
	if (LockOnReticle)
	{
		const AActor* Locked = CachedPlayer->GetLockedTarget();
		const UPostureComponent* LockedPosture = Locked ? Locked->FindComponentByClass<UPostureComponent>() : nullptr;
		FVector2D ScreenPos = FVector2D::ZeroVector;
		if (PC && Locked && LockedPosture && LockedPosture->IsAlive() &&
			PC->ProjectWorldLocationToScreen(Locked->GetActorLocation() + FVector(0.0f, 0.0f, 38.0f), ScreenPos, true) &&
			IsInViewport(ScreenPos))
		{
			if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(LockOnReticle->Slot))
			{
				CanvasSlot->SetPosition(ScreenPos / DPIScale);
			}
			const bool bBroken = LockedPosture->IsPostureBroken();
			LockOnReticle->SetText(FText::FromString(bBroken ? TEXT("●") : TEXT("◉")));
			LockOnReticle->SetColorAndOpacity(FSlateColor(bBroken ? FLinearColor(0.98f, 0.12f, 0.12f, 1.0f) : FLinearColor(0.98f, 0.98f, 0.98f, 0.95f)));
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
		const AGrapplePoint* GrapplePt = (PC && GrappleComp && !GrappleComp->IsGrappling()) ? GrappleComp->FindBestGrapplePoint() : nullptr;
		if (PC && GrapplePt && PC->ProjectWorldLocationToScreen(GrapplePt->GetActorLocation(), GrappleScreenPos, true) && IsInViewport(GrappleScreenPos))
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
		const bool bPlayerDead = PlayerPosture && !PlayerPosture->IsAlive();
		if (bPlayerDead)
		{
			if (UTextBlock* PromptTextBlock = Cast<UTextBlock>(DeathblowPrompt))
			{
				const FString PromptText = (PlayerPosture->GetRemainingResurrectionNodes() > 0)
					? TEXT("DEATH — PRESS [E] TO RESURRECT")
					: TEXT("DEATH — PRESS [E] TO RESPAWN AT IDOL");
				PromptTextBlock->SetText(FText::FromString(PromptText));
			}
			DeathblowPrompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else if (bHasTarget && TargetPosture->IsPostureBroken())
		{
			if (UTextBlock* PromptTextBlock = Cast<UTextBlock>(DeathblowPrompt))
			{
				PromptTextBlock->SetText(FText::FromString(TEXT("DEATHBLOW [LMB]")));
			}
			DeathblowPrompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			DeathblowPrompt->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}
