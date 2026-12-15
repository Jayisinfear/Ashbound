#include "Combat/CombatDebugSubsystem.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Combat/InputBufferComponent.h"
#include "Combat/WeaponTraceComponent.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

static TAutoConsoleVariable<int32> CVarDebugCombat(
	TEXT("ashbound.DebugCombat"),
	0,
	TEXT("Set to 1 to display live Ashbound combat state, posture, timestamps, and ResolveHit outcomes."),
	ECVF_Default);

bool UCombatDebugSubsystem::IsDebugEnabled()
{
	return CVarDebugCombat.GetValueOnGameThread() > 0;
}

TStatId UCombatDebugSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCombatDebugSubsystem, STATGROUP_Tickables);
}

void UCombatDebugSubsystem::RecordResolutionEvent(
	const AActor* Attacker,
	const AActor* Defender,
	EResolveHitOutcome Outcome,
	double GuardDeltaSec)
{
	LastResolutionSummary = FString::Printf(
		TEXT("%s -> %s : %s (guardDelta=%.3fs)"),
		*GetNameSafe(Attacker),
		*GetNameSafe(Defender),
		AshboundCombat::LexToString(Outcome),
		GuardDeltaSec);
	LastResolutionTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
}

void UCombatDebugSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!IsDebugEnabled() || !GEngine || !GetWorld())
	{
		return;
	}

	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
	if (!PlayerPawn)
	{
		return;
	}

	const UCombatStateComponent* StateComp = PlayerPawn->FindComponentByClass<UCombatStateComponent>();
	const UPostureComponent* PostureComp = PlayerPawn->FindComponentByClass<UPostureComponent>();
	const UInputBufferComponent* BufferComp = PlayerPawn->FindComponentByClass<UInputBufferComponent>();
	const UWeaponTraceComponent* TraceComp = PlayerPawn->FindComponentByClass<UWeaponTraceComponent>();

	FString Line = TEXT("[Ashbound.DebugCombat]\n");
	if (PostureComp)
	{
		Line += FString::Printf(
			TEXT("Player HP: %.1f/%.1f | Posture: %.1f/%.1f | Nodes: %d | Gourd: %d\n"),
			PostureComp->GetHealth(), PostureComp->MaxHealth,
			PostureComp->GetPosture(), PostureComp->MaxPosture,
			PostureComp->GetRemainingDeathblowNodes(),
			PostureComp->GetRemainingGourdCharges());
	}
	if (StateComp)
	{
		Line += FString::Printf(
			TEXT("Tags: %s | TraceActive: %s\n"),
			*StateComp->GetActiveTags().ToStringSimple(),
			(TraceComp && TraceComp->IsSwingActive()) ? TEXT("YES") : TEXT("NO"));
		if (const AActor* Target = StateComp->GetCurrentTarget())
		{
			if (const UPostureComponent* TPosture = Target->FindComponentByClass<UPostureComponent>())
			{
				Line += FString::Printf(
					TEXT("Target (%s) HP: %.1f/%.1f | Posture: %.1f/%.1f | Nodes: %d\n"),
					*Target->GetName(),
					TPosture->GetHealth(), TPosture->MaxHealth,
					TPosture->GetPosture(), TPosture->MaxPosture,
					TPosture->GetRemainingDeathblowNodes());
			}
		}
	}
	if (BufferComp)
	{
		Line += FString::Printf(
			TEXT("DeflectWin: %.3fs (Spam=%d) | LastGuardT=%.2fs\n"),
			BufferComp->GetEffectiveDeflectWindowSec(),
			BufferComp->GetRecentSpamCount(),
			BufferComp->GetLastGuardPressTime());
	}
	if (!LastResolutionSummary.IsEmpty())
	{
		Line += FString::Printf(TEXT("Last ResolveHit: %s"), *LastResolutionSummary);
	}

	GEngine->AddOnScreenDebugMessage(9042, 0.05f, FColor::Cyan, Line);
}
