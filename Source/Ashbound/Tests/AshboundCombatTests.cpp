#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Combat/AshboundCombatTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAshboundResolveHitTest,
	"Ashbound.Combat.ResolveHitPriority",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshboundResolveHitTest::RunTest(const FString& Parameters)
{
	using namespace AshboundCombat;

	FAttackSpec Slash;
	Slash.HealthDamage = 25.0f;
	Slash.PostureDamage = 20.0f;
	Slash.BlockedPostureDamage = 30.0f;
	Slash.DeflectedAttackerPostureDamage = 40.0f;

	// 1. Deflect within timestamp window beats Hit/Block and never breaks defender posture.
	FDefenderCombatState Deflecting;
	Deflecting.bIsGuarding = true;
	Deflecting.GuardPressedTime = 1.00;
	Deflecting.HitTime = 1.10;
	Deflecting.EffectiveDeflectWindowSec = 0.15f;

	const FResolveHitResult DeflectRes = ResolveHit(Slash, Deflecting, 99.0f, 100.0f);
	TestEqual(TEXT("Deflect outcome"), DeflectRes.Outcome, EResolveHitOutcome::Deflected);
	TestEqual(TEXT("Deflect zero health dmg"), DeflectRes.DefenderHealthDamage, 0.0f);
	TestFalse(TEXT("Deflect never posture-breaks defender"), DeflectRes.bBreakDefenderPosture);
	TestEqual(TEXT("Deflect damages attacker posture"), DeflectRes.AttackerPostureDamage, 40.0f);
	TestEqual(TEXT("Deflect causes zero defender posture damage"), DeflectRes.DefenderPostureDamage, 0.0f);

	// 2. Late guard becomes regular Block and can break posture.
	FDefenderCombatState Blocking = Deflecting;
	Blocking.HitTime = 1.30;
	const FResolveHitResult BlockRes = ResolveHit(Slash, Blocking, 80.0f, 100.0f);
	TestEqual(TEXT("Late guard is Blocked"), BlockRes.Outcome, EResolveHitOutcome::Blocked);
	TestTrue(TEXT("Block breaks posture at cap"), BlockRes.bBreakDefenderPosture);

	// 3. Perilous Thrust: Mikiri beats Dodge/Block; Deflect still works; regular Block fails.
	FAttackSpec Thrust = Slash;
	Thrust.PerilousType = EPerilousType::Thrust;
	Thrust.bBlockable = false;
	Thrust.bDeflectable = true;

	FDefenderCombatState MikiriDef;
	MikiriDef.bIsDodgingTowardAttacker = true;
	MikiriDef.bHasIFrames = true;
	const FResolveHitResult MikiriRes = ResolveHit(Thrust, MikiriDef, 0.0f, 100.0f);
	TestEqual(TEXT("Mikiri takes priority over i-frames"), MikiriRes.Outcome, EResolveHitOutcome::MikiriCountered);
	TestEqual(TEXT("Mikiri posture dmg"), MikiriRes.AttackerPostureDamage, Thrust.MikiriAttackerPostureDamage);

	const FResolveHitResult ThrustBlockFail = ResolveHit(Thrust, Blocking, 0.0f, 100.0f);
	TestEqual(TEXT("Unblockable thrust hits regular blocker"), ThrustBlockFail.Outcome, EResolveHitOutcome::Hit);

	// 4. Perilous Sweep (v1.1): Airborne JumpKick counters; plain Airborne dodges; Guarding gets hit.
	FAttackSpec Sweep = Slash;
	Sweep.PerilousType = EPerilousType::Sweep;
	Sweep.bBlockable = false;
	Sweep.bDeflectable = false;

	FDefenderCombatState JumpKickDef;
	JumpKickDef.bIsAirborne = true;
	JumpKickDef.bIsPerformingJumpKick = true;
	const FResolveHitResult KickRes = ResolveHit(Sweep, JumpKickDef, 0.0f, 100.0f);
	TestEqual(TEXT("JumpKick counters Sweep"), KickRes.Outcome, EResolveHitOutcome::JumpKickCountered);

	JumpKickDef.bIsPerformingJumpKick = false;
	const FResolveHitResult JumpDodgeRes = ResolveHit(Sweep, JumpKickDef, 0.0f, 100.0f);
	TestEqual(TEXT("Airborne jump dodges Sweep"), JumpDodgeRes.Outcome, EResolveHitOutcome::Dodged);

	const FResolveHitResult SweepHitDeflect = ResolveHit(Sweep, Deflecting, 0.0f, 100.0f);
	TestEqual(TEXT("Sweep cannot be deflected"), SweepHitDeflect.Outcome, EResolveHitOutcome::Hit);

	// 5. Healing interruption rule.
	FDefenderCombatState HealingDef;
	HealingDef.bIsHealing = true;
	FAttackSpec LightChip = Slash;
	LightChip.bCausesInterrupt = false;
	const FResolveHitResult HealHit = ResolveHit(LightChip, HealingDef, 0.0f, 100.0f);
	TestTrue(TEXT("Any landed hit interrupts healing"), HealHit.bInterruptDefenderAction);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAshboundPostureMathTest,
	"Ashbound.Combat.PostureAndAntiSpamMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshboundPostureMathTest::RunTest(const FString& Parameters)
{
	using namespace AshboundCombat;

	// Anti-spam deflect window decay
	TestEqual(TEXT("No spam keeps base window"), ComputeEffectiveDeflectWindow(0.15f, 0.05f, 0, 0.03f), 0.15f);
	TestEqual(TEXT("Spam decays window"), ComputeEffectiveDeflectWindow(0.15f, 0.05f, 2, 0.03f), 0.09f);
	TestEqual(TEXT("Spam clamps at min window"), ComputeEffectiveDeflectWindow(0.15f, 0.05f, 10, 0.03f), 0.05f);

	// Zero max posture & non-finite safety
	FAttackSpec ZeroTest;
	ZeroTest.PostureDamage = 0.0f;
	FDefenderCombatState OpenDef;
	const FResolveHitResult ZeroCapRes = ResolveHit(ZeroTest, OpenDef, 0.0f, 0.0f);
	TestFalse(TEXT("Zero max posture never triggers posture break"), ZeroCapRes.bBreakDefenderPosture);
	const FResolveHitResult NanRes = ResolveHit(ZeroTest, OpenDef, NAN, 100.0f);
	TestFalse(TEXT("NaN posture sanitized safely"), NanRes.bBreakDefenderPosture);

	// HP-scaled posture regen & guard acceleration
	const float FullHpRegen = ComputePostureRegenRate(20.0f, 100.0f, 100.0f, false);
	const float LowHpRegen = ComputePostureRegenRate(20.0f, 0.0f, 100.0f, false);
	const float GuardRegen = ComputePostureRegenRate(20.0f, 100.0f, 100.0f, true);
	const float BurnRegen = ComputePostureRegenRate(20.0f, 100.0f, 100.0f, false, true);

	TestEqual(TEXT("Full HP base regen"), FullHpRegen, 20.0f);
	TestEqual(TEXT("Zero HP slows regen to 25%"), LowHpRegen, 5.0f);
	TestTrue(TEXT("Guarding accelerates regen"), GuardRegen > FullHpRegen);
	TestEqual(TEXT("Burning halts posture regen"), BurnRegen, 0.0f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
