#include "Combat/InputBufferComponent.h"
#include "Engine/World.h"

UInputBufferComponent::UInputBufferComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

double UInputBufferComponent::GetNowSeconds() const
{
	if (const UWorld* World = GetWorld())
	{
		return World->GetTimeSeconds();
	}
	return FPlatformTime::Seconds();
}

void UInputBufferComponent::BufferInput(EBufferedCombatInput InputType)
{
	if (InputType == EBufferedCombatInput::None)
	{
		return;
	}
	BufferedInput = InputType;
	BufferedTimestamp = GetNowSeconds();
}

EBufferedCombatInput UInputBufferComponent::PeekValidInput() const
{
	if (BufferedInput == EBufferedCombatInput::None)
	{
		return EBufferedCombatInput::None;
	}
	const double Age = GetNowSeconds() - BufferedTimestamp;
	return (Age >= 0.0 && Age <= static_cast<double>(BufferExpirationSec))
		? BufferedInput
		: EBufferedCombatInput::None;
}

EBufferedCombatInput UInputBufferComponent::ConsumeBufferedInput()
{
	const EBufferedCombatInput Valid = PeekValidInput();
	ClearBuffer();
	return Valid;
}

void UInputBufferComponent::ClearBuffer()
{
	BufferedInput = EBufferedCombatInput::None;
	BufferedTimestamp = -10.0;
}

void UInputBufferComponent::RecordGuardPress()
{
	const double Now = GetNowSeconds();
	RecentGuardPressTimestamps.RemoveAll([Now, Window = static_cast<double>(SpamResetIdleSec)](double Ts)
	{
		return (Now - Ts) > Window || Ts > Now;
	});
	LastGuardPressTime = Now;
	RecentGuardPressTimestamps.Add(Now);
}

int32 UInputBufferComponent::GetRecentSpamCount() const
{
	const double Now = GetNowSeconds();
	const double Window = static_cast<double>(SpamResetIdleSec);
	int32 Recent = 0;
	for (double Ts : RecentGuardPressTimestamps)
	{
		if ((Now - Ts) >= 0.0 && (Now - Ts) <= Window)
		{
			++Recent;
		}
	}
	// First press in a fresh window has 0 prior spam presses.
	return FMath::Max(0, Recent - 1);
}

float UInputBufferComponent::GetEffectiveDeflectWindowSec() const
{
	return AshboundCombat::ComputeEffectiveDeflectWindow(
		BaseDeflectWindowSec,
		MinDeflectWindowSec,
		GetRecentSpamCount(),
		SpamWindowDecaySec);
}
