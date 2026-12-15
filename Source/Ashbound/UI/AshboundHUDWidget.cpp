#include "UI/AshboundHUDWidget.h"
#include "AshboundCharacter.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Components/ProstheticComponent.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"

void UAshboundHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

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
}

void UAshboundHUDWidget::HandlePerilousTelegraph(EPerilousType PerilousType, AActor* SourceActor)
{
	if (PerilousKanjiBanner && GetWorld())
	{
		PerilousKanjiBanner->SetVisibility(ESlateVisibility::HitTestInvisible);
		PerilousHideWorldTime = GetWorld()->GetTimeSeconds() + 0.75;
	}
}

void UAshboundHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	CacheAndBindPlayer();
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
		const bool bCanDeathblow = bHasTarget && TargetPosture->IsPostureBroken();
		DeathblowPrompt->SetVisibility(bCanDeathblow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (PerilousKanjiBanner && GetWorld() && GetWorld()->GetTimeSeconds() >= PerilousHideWorldTime)
	{
		PerilousKanjiBanner->SetVisibility(ESlateVisibility::Collapsed);
	}
}
