#include "Combat/AshboundCombatTypes.h"

FAttackSpec FAttackFrameDataRow::ToAttackSpec() const
{
	FAttackSpec Spec;
	Spec.HealthDamage = HealthDamage;
	Spec.PostureDamage = PostureDamage;
	Spec.BlockedHealthChip = BlockedHealthChip;
	Spec.BlockedPostureDamage = BlockedPostureDamage;
	Spec.DeflectedAttackerPostureDamage = DeflectedAttackerPostureDamage;
	Spec.BlockedPushbackImpulse = BlockedPushbackImpulse;
	Spec.HitPushbackImpulse = HitPushbackImpulse;
	Spec.HitstopDuration = HitstopDuration;
	Spec.PerilousType = PerilousType;
	Spec.bBlockable = bBlockable;
	Spec.bDeflectable = bDeflectable;
	Spec.bCausesInterrupt = bCausesInterrupt;
	Spec.bAttackerHasSuperArmor = bAttackerHasSuperArmor;
	return Spec;
}

namespace AshboundCombat
{
	namespace
	{
		float SanitizeNonNegative(float Value)
		{
			return FMath::IsFinite(Value) ? FMath::Max(0.0f, Value) : 0.0f;
		}
	}

	FResolveHitResult ResolveHit(
		const FAttackSpec& Attack,
		const FDefenderCombatState& Defender,
		float DefenderCurrentPosture,
		float DefenderMaxPosture)
	{
		FResolveHitResult Out;

		// 1. Dead or invulnerable actors ignore hits completely.
		if (!Defender.bIsAlive || Defender.bIsInvulnerable)
		{
			Out.Outcome = EResolveHitOutcome::Ignored;
			return Out;
		}

		const float SafeCurrentPosture = SanitizeNonNegative(DefenderCurrentPosture);
		const float SafeMaxPosture = SanitizeNonNegative(DefenderMaxPosture);
		const float SafeHealthDamage = SanitizeNonNegative(Attack.HealthDamage);
		const float SafePostureDamage = SanitizeNonNegative(Attack.PostureDamage);
		const float SafeBlockedChip = SanitizeNonNegative(Attack.BlockedHealthChip);
		const float SafeBlockedPosture = SanitizeNonNegative(Attack.BlockedPostureDamage);
		const float SafeDeflectAttackerPosture = SanitizeNonNegative(Attack.DeflectedAttackerPostureDamage);
		const float SafeMikiriPosture = SanitizeNonNegative(Attack.MikiriAttackerPostureDamage);
		const float SafeJumpKickPosture = SanitizeNonNegative(Attack.JumpKickAttackerPostureDamage);
		const float SafeBlockPush = SanitizeNonNegative(Attack.BlockedPushbackImpulse);
		const float SafeHitPush = SanitizeNonNegative(Attack.HitPushbackImpulse);
		const float SafeHitstop = SanitizeNonNegative(Attack.HitstopDuration);
		const float SafeDeflectWindow = SanitizeNonNegative(Defender.EffectiveDeflectWindowSec);

		// 2. Mikiri Counter takes priority against Perilous Thrusts when dashing/dodging forward.
		if (Attack.PerilousType == EPerilousType::Thrust &&
			Defender.bFacingAttacker &&
			(Defender.bIsInMikiriWindow || Defender.bIsDodgingTowardAttacker))
		{
			Out.Outcome = EResolveHitOutcome::MikiriCountered;
			Out.AttackerPostureDamage = SafeMikiriPosture;
			Out.HitstopDuration = FMath::Max(SafeHitstop, 0.08f);
			Out.bTriggerSteelVFX = true;
			return Out;
		}

		// 3. Perilous Sweep: Jump-Kick counter (v1.1) or clean airborne jump-dodge.
		if (Attack.PerilousType == EPerilousType::Sweep && Defender.bIsAirborne)
		{
			if (Defender.bIsPerformingJumpKick)
			{
				Out.Outcome = EResolveHitOutcome::JumpKickCountered;
				Out.AttackerPostureDamage = SafeJumpKickPosture;
				Out.HitstopDuration = FMath::Max(SafeHitstop, 0.07f);
				Out.bTriggerSteelVFX = false;
			}
			else
			{
				Out.Outcome = EResolveHitOutcome::Dodged;
			}
			return Out;
		}

		// 4. Dodge i-frames beat standard strikes and grabs.
		if (Defender.bHasIFrames)
		{
			Out.Outcome = EResolveHitOutcome::Dodged;
			return Out;
		}

		// 5. Timestamp-driven Deflect (valid for deflectable attacks including Perilous Thrusts).
		if (Defender.bIsGuarding && Defender.bFacingAttacker && Attack.bDeflectable &&
			FMath::IsFinite(Defender.HitTime) && FMath::IsFinite(Defender.GuardPressedTime))
		{
			const double TimeSinceGuard = Defender.HitTime - Defender.GuardPressedTime;
			if (TimeSinceGuard >= 0.0 && TimeSinceGuard <= static_cast<double>(SafeDeflectWindow))
			{
				Out.Outcome = EResolveHitOutcome::Deflected;
				// Deflecting adds posture to defender (for tension) but NEVER posture-breaks the defender.
				const float MaxSafeSelfPosture = SafeMaxPosture > 0.0f
					? FMath::Max(0.0f, (SafeMaxPosture - 1.0f) - SafeCurrentPosture)
					: 0.0f;
				Out.DefenderPostureDamage = FMath::Min(SafeBlockedPosture * 0.35f, MaxSafeSelfPosture);
				Out.AttackerPostureDamage = SafeDeflectAttackerPosture;
				Out.PushbackImpulse = SafeBlockPush * 0.4f;
				Out.HitstopDuration = SafeHitstop;
				Out.bBreakDefenderPosture = false;
				Out.bTriggerSteelVFX = true;
				return Out;
			}
		}

		// 6. Regular Block (blocked only if bBlockable; Perilous attacks have bBlockable = false).
		if (Defender.bIsGuarding && Defender.bFacingAttacker && Attack.bBlockable)
		{
			Out.Outcome = EResolveHitOutcome::Blocked;
			Out.DefenderHealthDamage = SafeBlockedChip;
			Out.DefenderPostureDamage = SafeBlockedPosture;
			Out.PushbackImpulse = SafeBlockPush;
			Out.HitstopDuration = SafeHitstop * 0.65f;
			Out.bBreakDefenderPosture = (SafeMaxPosture > 0.0f) &&
				(static_cast<double>(SafeCurrentPosture) + static_cast<double>(SafeBlockedPosture) >= static_cast<double>(SafeMaxPosture));
			Out.bTriggerSteelVFX = true;
			return Out;
		}

		// 7. Unblocked Hit (always interrupts healing or non-armored actions when bCausesInterrupt is set).
		Out.Outcome = EResolveHitOutcome::Hit;
		Out.DefenderHealthDamage = SafeHealthDamage;
		Out.DefenderPostureDamage = SafePostureDamage;
		Out.PushbackImpulse = SafeHitPush;
		Out.HitstopDuration = SafeHitstop * 0.5f;
		Out.bBreakDefenderPosture = (SafeMaxPosture > 0.0f) &&
			(static_cast<double>(SafeCurrentPosture) + static_cast<double>(SafePostureDamage) >= static_cast<double>(SafeMaxPosture));
		Out.bInterruptDefenderAction = Attack.bCausesInterrupt || Defender.bIsHealing;
		Out.bTriggerSteelVFX = false;
		return Out;
	}

	float ComputeEffectiveDeflectWindow(
		float BaseWindowSec,
		float MinWindowSec,
		int32 RecentSpamCount,
		float DecayPerSpamSec)
	{
		const float ClampedMin = FMath::IsFinite(MinWindowSec) ? FMath::Max(0.01f, MinWindowSec) : 0.01f;
		const float ClampedBase = FMath::IsFinite(BaseWindowSec) ? FMath::Max(ClampedMin, BaseWindowSec) : ClampedMin;
		const float SafeDecay = FMath::IsFinite(DecayPerSpamSec) ? FMath::Max(0.0f, DecayPerSpamSec) : 0.0f;
		const int32 Spam = FMath::Max(0, RecentSpamCount);
		const double Penalty = static_cast<double>(Spam) * static_cast<double>(SafeDecay);
		const double Window = static_cast<double>(ClampedBase) - Penalty;
		const double ClampedWindow = FMath::Max(
			static_cast<double>(ClampedMin),
			FMath::IsFinite(Window) ? Window : static_cast<double>(ClampedMin));
		return FMath::Max(ClampedMin, static_cast<float>(ClampedWindow));
	}

	float ComputePostureRegenRate(
		float BaseRegenPerSec,
		float CurrentHealth,
		float MaxHealth,
		bool bIsGuarding,
		bool bIsBurning)
	{
		if (!FMath::IsFinite(BaseRegenPerSec) ||
			!FMath::IsFinite(CurrentHealth) ||
			!FMath::IsFinite(MaxHealth) ||
			BaseRegenPerSec <= 0.0f || MaxHealth <= 0.0f || bIsBurning)
		{
			return 0.0f;
		}

		const double HealthRatio = FMath::Clamp(static_cast<double>(CurrentHealth) / static_cast<double>(MaxHealth), 0.0, 1.0);
		double HealthScalar = 1.0;
		if (HealthRatio < 0.75)
		{
			HealthScalar = FMath::Lerp(0.25, 1.0, HealthRatio / 0.75);
		}

		const double Rate = static_cast<double>(BaseRegenPerSec) * HealthScalar * (bIsGuarding ? 1.85 : 1.0);
		return FMath::IsFinite(Rate) ? FMath::Clamp(static_cast<float>(Rate), 0.0f, 10000.0f) : 0.0f;
	}

	const TCHAR* LexToString(EResolveHitOutcome Outcome)
	{
		switch (Outcome)
		{
		case EResolveHitOutcome::Ignored: return TEXT("Ignored");
		case EResolveHitOutcome::Hit: return TEXT("Hit");
		case EResolveHitOutcome::Blocked: return TEXT("Blocked");
		case EResolveHitOutcome::Deflected: return TEXT("Deflected");
		case EResolveHitOutcome::Dodged: return TEXT("Dodged");
		case EResolveHitOutcome::MikiriCountered: return TEXT("MikiriCountered");
		case EResolveHitOutcome::JumpKickCountered: return TEXT("JumpKickCountered");
		default: return TEXT("Unknown");
		}
	}
}
