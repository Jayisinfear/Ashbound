#include "UI/AshboundHUDWidget.h"
#include "AshboundCharacter.h"
#include "AI/AshboundBossCharacter.h"
#include "World/BossArenaGate.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Components/ProstheticComponent.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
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

	PerilousHideWorldTime = 0.0;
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
	if (PerilousKanjiBanner && GetWorld() && GetWorld()->GetTimeSeconds() >= PerilousHideWorldTime)
	{
		PerilousKanjiBanner->SetVisibility(ESlateVisibility::Collapsed);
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
			EmblemCountText->SetText(FText::AsNumber(Prosthetic->GetRemainingEmblems()));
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
			TargetDeathblowPipsText->SetText(FText::AsNumber(TargetPosture->GetRemainingDeathblowNodes()));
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
