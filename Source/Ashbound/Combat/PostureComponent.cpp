#include "Combat/PostureComponent.h"
#include "Combat/AshboundCombatTypes.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "NiagaraFunctionLibrary.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"

static TAutoConsoleVariable<int32> CVarInfiniteGourd(
	TEXT("ashbound.InfiniteGourd"),
	0,
	TEXT("Set to 1 to keep Healing Gourd charges infinite during boss playtesting."),
	ECVF_Cheat);

UPostureComponent::UPostureComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UPostureComponent::BeginPlay()
{
	Super::BeginPlay();
	RestoreAll();
}

void UPostureComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (bBurning && !bIsDead && GetWorld())
	{
		if (BurnEndWorldTime <= 0.0)
		{
			BurnEndWorldTime = Now + 4.5;
			NextBurnTickWorldTime = Now + 0.65;
		}
		else if (Now >= BurnEndWorldTime)
		{
			bBurning = false;
			BurnEndWorldTime = 0.0;
			NextBurnTickWorldTime = 0.0;
		}
		else if (Now >= NextBurnTickWorldTime)
		{
			NextBurnTickWorldTime = Now + 0.65;
			ApplyHealthDamage(6.0f);
			if (AActor* Owner = GetOwner())
			{
				if (const UCombatStateComponent* State = Owner->FindComponentByClass<UCombatStateComponent>())
				{
					if (State->FeedbackData)
					{
						UNiagaraSystem* BurnFX = State->FeedbackData->AshEmbersVFX
							? State->FeedbackData->AshEmbersVFX.Get()
							: State->FeedbackData->FlameVentVFX.Get();
						if (BurnFX)
						{
							UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), BurnFX, Owner->GetActorLocation() + FVector(0.0f, 0.0f, 20.0f), FRotator::ZeroRotator, FVector(0.45f));
						}
					}
				}
			}
		}
	}
	if (!FMath::IsFinite(CurrentStamina))
	{
		CurrentStamina = 0.0f;
	}
	else if (!bIsDead && FMath::IsFinite(DeltaTime) && DeltaTime > 0.0f && CurrentStamina < MaxStamina && (Now - LastStaminaUseTime) >= static_cast<double>(StaminaRegenDelaySec))
	{
		CurrentStamina = FMath::Min(MaxStamina, CurrentStamina + StaminaRegenPerSec * DeltaTime);
	}
	if (bIsDead || bIsPostureBroken || CurrentPosture <= 0.0f)
	{
		return;
	}

	if ((Now - LastPostureHitTime) < static_cast<double>(PostureRegenDelaySec))
	{
		return;
	}

	const float RegenRate = AshboundCombat::ComputePostureRegenRate(
		BasePostureRegenPerSec,
		CurrentHealth,
		MaxHealth,
		bGuarding,
		bBurning);

	if (RegenRate > 0.0f)
	{
		CurrentPosture = FMath::Max(0.0f, CurrentPosture - RegenRate * DeltaTime);
		BroadcastVitals();
	}
}

void UPostureComponent::ApplyHealthDamage(float Amount)
{
	if (bIsDead || !FMath::IsFinite(Amount) || Amount <= 0.0f)
	{
		return;
	}

	CurrentHealth = FMath::Max(0.0f, CurrentHealth - Amount);
	LastDamageTakenAmount = Amount;
	if (CurrentHealth <= 0.0f)
	{
		// Health reaching 0 consumes one Deathblow node if multiple nodes remain.
		bBurning = false;
		bGuarding = false;
		BurnEndWorldTime = 0.0;
		NextBurnTickWorldTime = 0.0;
		if (RemainingDeathblowNodes > 1)
		{
			RemainingDeathblowNodes -= 1;
			CurrentHealth = MaxHealth;
			CurrentPosture = 0.0f;
			bIsPostureBroken = false;
			BroadcastVitals();
			OnDeathblowNodesChanged.Broadcast(RemainingDeathblowNodes, MaxDeathblowNodes);
			return;
		}
		else
		{
			RemainingDeathblowNodes = 0;
			bIsDead = true;
			BroadcastVitals();
			OnDeathblowNodesChanged.Broadcast(0, MaxDeathblowNodes);
			OnActorDied.Broadcast(GetOwner());
			return;
		}
	}
	BroadcastVitals();
}

bool UPostureComponent::ApplyPostureDamage(float Amount, bool bAllowPostureBreak)
{
	if (bIsDead || !FMath::IsFinite(Amount) || Amount <= 0.0f)
	{
		return false;
	}

	LastPostureHitTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	if (!bAllowPostureBreak)
	{
		if (bIsPostureBroken)
		{
			return false;
		}
		CurrentPosture = FMath::Min(FMath::Max(0.0f, MaxPosture - 1.0f), CurrentPosture + Amount);
		BroadcastVitals();
		return false;
	}

	CurrentPosture = FMath::Min(MaxPosture, CurrentPosture + Amount);
	const bool bJustBroke = !bIsPostureBroken && (CurrentPosture >= MaxPosture);
	if (bJustBroke)
	{
		bIsPostureBroken = true;
	}
	BroadcastVitals();
	if (bJustBroke)
	{
		OnPostureBroken.Broadcast(GetOwner());
	}
	return bJustBroke;
}

void UPostureComponent::ClearPostureBreak()
{
	if (bIsDead)
	{
		return;
	}
	bIsPostureBroken = false;
	CurrentPosture = 0.0f;
	BroadcastVitals();
}

bool UPostureComponent::ConsumeDeathblowNode()
{
	if (bIsDead)
	{
		return false;
	}

	RemainingDeathblowNodes = FMath::Max(0, RemainingDeathblowNodes - 1);
	bIsPostureBroken = false;
	bBurning = false;
	bGuarding = false;
	BurnEndWorldTime = 0.0;
	NextBurnTickWorldTime = 0.0;
	CurrentPosture = 0.0f;
	if (RemainingDeathblowNodes <= 0)
	{
		CurrentHealth = 0.0f;
		bIsDead = true;
		BroadcastVitals();
		OnDeathblowNodesChanged.Broadcast(RemainingDeathblowNodes, MaxDeathblowNodes);
		OnActorDied.Broadcast(GetOwner());
	}
	else
	{
		CurrentHealth = MaxHealth;
		BroadcastVitals();
		OnDeathblowNodesChanged.Broadcast(RemainingDeathblowNodes, MaxDeathblowNodes);
	}
	return true;
}

bool UPostureComponent::TryConsumeGourdCharge()
{
	if (bIsDead)
	{
		return false;
	}
	if (CVarInfiniteGourd.GetValueOnGameThread() > 0)
	{
		return true;
	}
	if (RemainingGourdCharges <= 0)
	{
		return false;
	}
	RemainingGourdCharges -= 1;
	return true;
}

void UPostureComponent::ApplyHealAmount(float Amount)
{
	if (bIsDead || !FMath::IsFinite(Amount) || Amount <= 0.0f)
	{
		return;
	}
	CurrentHealth = FMath::Min(MaxHealth, CurrentHealth + Amount);
	BroadcastVitals();
}

bool UPostureComponent::TryConsumeResurrection()
{
	if (!bIsDead || RemainingResurrectionNodes <= 0)
	{
		return false;
	}
	RemainingResurrectionNodes -= 1;
	bIsDead = false;
	bIsPostureBroken = false;
	bBurning = false;
	bGuarding = false;
	BurnEndWorldTime = 0.0;
	NextBurnTickWorldTime = 0.0;
	CurrentHealth = MaxHealth * 0.5f;
	CurrentPosture = 0.0f;
	RemainingDeathblowNodes = FMath::Max(1, MaxDeathblowNodes);
	BroadcastVitals();
	OnDeathblowNodesChanged.Broadcast(RemainingDeathblowNodes, MaxDeathblowNodes);
	return true;
}

void UPostureComponent::SetBurningState(bool bInBurning)
{
	bBurning = bInBurning;
	if (bInBurning && GetWorld())
	{
		const double Now = GetWorld()->GetTimeSeconds();
		BurnEndWorldTime = Now + 4.5;
		NextBurnTickWorldTime = Now + 0.65;
	}
	else
	{
		BurnEndWorldTime = 0.0;
		NextBurnTickWorldTime = 0.0;
	}
}

bool UPostureComponent::TryConsumeStamina(float Amount)
{
	if (bIsDead || !FMath::IsFinite(Amount) || Amount <= 0.0f)
	{
		return false;
	}
	if (!FMath::IsFinite(CurrentStamina) || CurrentStamina <= 0.5f)
	{
		return false;
	}
	// Soulsborne rule: any positive stamina lets you commit the action (drains cleanly to 0).
	CurrentStamina = FMath::Max(0.0f, CurrentStamina - Amount);
	LastStaminaUseTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	return true;
}

void UPostureComponent::ClampHealthToMax()
{
	if (CurrentHealth > MaxHealth)
	{
		CurrentHealth = MaxHealth;
		BroadcastVitals();
	}
}

void UPostureComponent::ClampStaminaToMax()
{
	if (CurrentStamina > MaxStamina)
	{
		CurrentStamina = MaxStamina;
	}
}

void UPostureComponent::RestoreAll()
{
	MaxHealth = FMath::IsFinite(MaxHealth) ? FMath::Max(1.0f, MaxHealth) : 1.0f;
	MaxPosture = FMath::IsFinite(MaxPosture) ? FMath::Max(1.0f, MaxPosture) : 1.0f;
	MaxStamina = FMath::IsFinite(MaxStamina) ? FMath::Max(1.0f, MaxStamina) : 1.0f;
	StaminaRegenPerSec = FMath::IsFinite(StaminaRegenPerSec) ? FMath::Max(0.0f, StaminaRegenPerSec) : 0.0f;
	StaminaRegenDelaySec = FMath::IsFinite(StaminaRegenDelaySec) ? FMath::Max(0.0f, StaminaRegenDelaySec) : 0.0f;
	MaxDeathblowNodes = FMath::Max(1, MaxDeathblowNodes);
	MaxGourdCharges = FMath::Max(0, MaxGourdCharges);
	MaxResurrectionNodes = FMath::Max(0, MaxResurrectionNodes);

	bIsDead = false;
	bIsPostureBroken = false;
	bGuarding = false;
	bBurning = false;
	BurnEndWorldTime = 0.0;
	NextBurnTickWorldTime = 0.0;
	LastDamageTakenAmount = 0.0f;
	CurrentHealth = MaxHealth;
	CurrentPosture = 0.0f;
	CurrentStamina = MaxStamina;
	RemainingDeathblowNodes = FMath::Max(1, MaxDeathblowNodes);
	RemainingGourdCharges = MaxGourdCharges;
	RemainingResurrectionNodes = MaxResurrectionNodes;
	LastPostureHitTime = GetWorld() ? (GetWorld()->GetTimeSeconds() - static_cast<double>(PostureRegenDelaySec)) : -10.0;
	LastStaminaUseTime = GetWorld() ? (GetWorld()->GetTimeSeconds() - static_cast<double>(StaminaRegenDelaySec)) : -10.0;
	OnDeathblowNodesChanged.Broadcast(RemainingDeathblowNodes, MaxDeathblowNodes);
	BroadcastVitals();
}

void UPostureComponent::BroadcastVitals()
{
	OnVitalsChanged.Broadcast(CurrentHealth, MaxHealth, CurrentPosture, MaxPosture);
}
