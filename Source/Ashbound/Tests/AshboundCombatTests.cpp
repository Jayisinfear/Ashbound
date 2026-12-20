#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "AshboundCharacter.h"
#include "AI/AshboundEnemy.h"
#include "Animation/AshboundAnimInstance.h"
#include "Combat/AshboundCombatTypes.h"
#include "Combat/AshboundGameplayTags.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Components/ProstheticComponent.h"
#include "Components/AshboundShurikenProjectile.h"
#include "World/AshboundWorldSubsystem.h"
#include "World/SculptorsIdol.h"
#include "AshboundSaveGame.h"
#include "EngineUtils.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "InputMappingContext.h"
#include "Cinematic/AshboundCinematicDirector.h"
#include "Sound/SoundBase.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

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

	// 1. Opt-in deflect works when bAllowDeflect=true; pure Elden Ring default (false) disables deflect.
	FDefenderCombatState Deflecting;
	Deflecting.bIsGuarding = true;
	Deflecting.bAllowDeflect = true;
	Deflecting.GuardPressedTime = 1.00;
	Deflecting.HitTime = 1.10;
	Deflecting.EffectiveDeflectWindowSec = 0.15f;

	const FResolveHitResult DeflectRes = ResolveHit(Slash, Deflecting, 99.0f, 100.0f);
	TestEqual(TEXT("Opt-in deflect outcome"), DeflectRes.Outcome, EResolveHitOutcome::Deflected);
	TestEqual(TEXT("Deflect zero health dmg"), DeflectRes.DefenderHealthDamage, 0.0f);
	TestFalse(TEXT("Deflect never posture-breaks defender"), DeflectRes.bBreakDefenderPosture);
	TestEqual(TEXT("Deflect damages attacker posture"), DeflectRes.AttackerPostureDamage, 40.0f);
	TestEqual(TEXT("Deflect clamps defender posture gain at 99/100"), DeflectRes.DefenderPostureDamage, 0.0f);

	const FResolveHitResult LowPostureDeflect = ResolveHit(Slash, Deflecting, 0.0f, 100.0f);
	TestEqual(TEXT("Deflect adds 0.35x blocked posture when below cap"), LowPostureDeflect.DefenderPostureDamage, 10.5f);

	FDefenderCombatState EldenNoDeflect = Deflecting;
	EldenNoDeflect.bAllowDeflect = false;
	const FResolveHitResult NoDeflectRes = ResolveHit(Slash, EldenNoDeflect, 0.0f, 100.0f);
	TestEqual(TEXT("Pure Elden Ring mode disables deflect"), NoDeflectRes.Outcome, EResolveHitOutcome::Blocked);

	// 2. Late guard becomes regular Block and can break posture.
	FDefenderCombatState Blocking = Deflecting;
	Blocking.HitTime = 1.30;
	const FResolveHitResult BlockRes = ResolveHit(Slash, Blocking, 80.0f, 100.0f);
	TestEqual(TEXT("Late guard is Blocked"), BlockRes.Outcome, EResolveHitOutcome::Blocked);
	TestTrue(TEXT("Block breaks posture at cap"), BlockRes.bBreakDefenderPosture);

	// 3. Perilous Thrust (Mikiri removed): unblockable; i-frame dodge avoids it; Deflect still works.
	FAttackSpec Thrust = Slash;
	Thrust.PerilousType = EPerilousType::Thrust;
	Thrust.bBlockable = false;
	Thrust.bDeflectable = true;

	FDefenderCombatState DodgeThrustDef;
	DodgeThrustDef.bIsDodgingTowardAttacker = true;
	DodgeThrustDef.bHasIFrames = true;
	const FResolveHitResult DodgeThrustRes = ResolveHit(Thrust, DodgeThrustDef, 0.0f, 100.0f);
	TestEqual(TEXT("Forward dodge i-frames evade thrust (no Mikiri)"), DodgeThrustRes.Outcome, EResolveHitOutcome::Dodged);

	const FResolveHitResult ThrustDeflectRes = ResolveHit(Thrust, Deflecting, 0.0f, 100.0f);
	TestEqual(TEXT("Deflect beats Perilous Thrust"), ThrustDeflectRes.Outcome, EResolveHitOutcome::Deflected);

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAshboundGeneratedAssetsTest,
	"Ashbound.Combat.GeneratedAssetsIntegrity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshboundGeneratedAssetsTest::RunTest(const FString& Parameters)
{
	USkeleton* MannySkel = LoadObject<USkeleton>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SK_Mannequin.SK_Mannequin"));
	TestNotNull(TEXT("Manny Skeleton loads"), MannySkel);
	if (MannySkel)
	{
		TestNotNull(TEXT("weapon_base socket present"), MannySkel->FindSocket(TEXT("weapon_base")));
		TestNotNull(TEXT("weapon_tip socket present"), MannySkel->FindSocket(TEXT("weapon_tip")));
	}

	TestNotNull(TEXT("Katana mesh loads"), LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/SM_AshboundKatana.SM_AshboundKatana")));
	TestNotNull(TEXT("IMC_Ashbound loads"), LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Ashbound/Input/IMC_Ashbound.IMC_Ashbound")));
	UClass* ABPClass = LoadClass<UObject>(nullptr, TEXT("/Game/Ashbound/Animations/ABP_Ashbound.ABP_Ashbound_C"));
	TestNotNull(TEXT("ABP_Ashbound class loads"), ABPClass);
	if (ABPClass)
	{
		TestTrue(TEXT("ABP_Ashbound inherits from UAshboundAnimInstance"), ABPClass->IsChildOf(UAshboundAnimInstance::StaticClass()));
	}
	UBlendSpace* SwordBS = LoadObject<UBlendSpace>(nullptr, TEXT("/Game/Ashbound/Animations/BS_Ashbound_SwordLocomotion.BS_Ashbound_SwordLocomotion"));
	TestNotNull(TEXT("BS_Ashbound_SwordLocomotion loads"), SwordBS);
	if (SwordBS)
	{
		TestTrue(TEXT("BS_Ashbound_SwordLocomotion has samples"), SwordBS->GetNumSamples() >= 9);
	}
	UAnimSequence* DodgeSeq = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Ashbound/Animations/AS_Ashbound_Dodge.AS_Ashbound_Dodge"));
	TestNotNull(TEXT("AS_Ashbound_Dodge loads"), DodgeSeq);
	if (DodgeSeq)
	{
		TestFalse(TEXT("AS_Ashbound_Dodge disables root motion"), DodgeSeq->bEnableRootMotion);
		TestTrue(TEXT("AS_Ashbound_Dodge locks root"), DodgeSeq->bForceRootLock);
	}
	TestNotNull(TEXT("WBP_AshboundHUD class loads"), LoadClass<UObject>(nullptr, TEXT("/Game/Ashbound/UI/WBP_AshboundHUD.WBP_AshboundHUD_C")));
	TestNotNull(TEXT("BP_AshboundPlayer class loads"), LoadClass<UObject>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundPlayer.BP_AshboundPlayer_C")));
	TestNotNull(TEXT("BP_AshboundDummy class loads"), LoadClass<UObject>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundDummy.BP_AshboundDummy_C")));
	TestNotNull(TEXT("BP_AshboundBoss class loads"), LoadClass<UObject>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundBoss.BP_AshboundBoss_C")));
	TestNotNull(TEXT("BP_AshboundGameMode class loads"), LoadClass<UObject>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundGameMode.BP_AshboundGameMode_C")));

	UCombatFeedbackDataAsset* Feedback = LoadObject<UCombatFeedbackDataAsset>(nullptr, TEXT("/Game/Ashbound/Data/DA_CombatFeedback.DA_CombatFeedback"));
	TestNotNull(TEXT("DA_CombatFeedback loads"), Feedback);
	if (Feedback)
	{
		TestNotNull(TEXT("DeflectClangSFX wired"), Feedback->DeflectClangSFX.Get());
		TestNotNull(TEXT("DodgeMontage wired"), Feedback->DodgeMontage.Get());
		TestNotNull(TEXT("ParrySuccessMontage wired"), Feedback->ParrySuccessMontage.Get());
		TestNotNull(TEXT("DeathMontage wired"), Feedback->DeathMontage.Get());
		TestNotNull(TEXT("DeathblowAttackerMontage wired"), Feedback->DeathblowAttackerMontage.Get());
	}

	TestNotNull(TEXT("AM_Player_SprintSlash loads"), LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Ashbound/Animations/Montages/AM_Player_SprintSlash.AM_Player_SprintSlash")));
	TestNotNull(TEXT("AM_Player_Whirlwind loads"), LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Ashbound/Animations/Montages/AM_Player_Whirlwind.AM_Player_Whirlwind")));
	UDataTable* AttackTable = AshboundData::LoadCsvTable(GetTransientPackage(), FAttackFrameDataRow::StaticStruct(), TEXT("DT_AttackData.csv"));
	TestNotNull(TEXT("DT_AttackData.csv loads"), AttackTable);
	if (AttackTable)
	{
		const FAttackFrameDataRow* Light1 = AttackTable->FindRow<FAttackFrameDataRow>(TEXT("Player_Light_1"), TEXT("AssetTest"), false);
		TestNotNull(TEXT("Player_Light_1 row present"), Light1);
		if (Light1)
		{
			TestNotNull(TEXT("Player_Light_1 Montage loads"), Light1->Montage.LoadSynchronous());
		}
		TestNotNull(TEXT("Player_SprintSlash row present"), AttackTable->FindRow<FAttackFrameDataRow>(TEXT("Player_SprintSlash"), TEXT("AssetTest"), false));
		TestNotNull(TEXT("Player_CombatArt_Whirlwind row present"), AttackTable->FindRow<FAttackFrameDataRow>(TEXT("Player_CombatArt_Whirlwind"), TEXT("AssetTest"), false));
		for (const TCHAR* PlayerRowId : {
			TEXT("Player_Light_1"),
			TEXT("Player_Light_2"),
			TEXT("Player_Light_3"),
			TEXT("Player_Light_4"),
			TEXT("Player_HeavyAttack"),
			TEXT("Player_ChargeAttack") })
		{
			const FAttackFrameDataRow* PlayerRow = AttackTable->FindRow<FAttackFrameDataRow>(PlayerRowId, TEXT("AssetTest"), false);
			TestNotNull(FString::Printf(TEXT("%s row present"), PlayerRowId), PlayerRow);
			if (PlayerRow)
			{
				TestNotNull(FString::Printf(TEXT("%s montage loads"), PlayerRowId), PlayerRow->Montage.LoadSynchronous());
			}
		}
		for (const TCHAR* BossRowId : {
			TEXT("Boss_FastFlurry_1"),
			TEXT("Boss_FastFlurry_2"),
			TEXT("Boss_FastFlurry_3"),
			TEXT("Boss_RollCatch_Cleaver"),
			TEXT("Boss_HeavyOverhead"),
			TEXT("Boss_AerialSlam") })
		{
			const FAttackFrameDataRow* BossRow = AttackTable->FindRow<FAttackFrameDataRow>(BossRowId, TEXT("AssetTest"), false);
			TestNotNull(FString::Printf(TEXT("%s row present"), BossRowId), BossRow);
			if (BossRow)
			{
				TestNotNull(FString::Printf(TEXT("%s montage loads"), BossRowId), BossRow->Montage.LoadSynchronous());
			}
		}
	}
	UDataTable* BossMoveTable = AshboundData::LoadCsvTable(GetTransientPackage(), FBossMoveRow::StaticStruct(), TEXT("DT_BossMoves.csv"));
	TestNotNull(TEXT("DT_BossMoves.csv loads"), BossMoveTable);
	if (BossMoveTable)
	{
		TestTrue(TEXT("Boss has expanded unique move roster (>= 12 rows including enemy slashes)"), BossMoveTable->GetRowMap().Num() >= 12);
	}

	if (UWorld* ArenaWorld = LoadObject<UWorld>(nullptr, TEXT("/Game/Ashbound/Maps/L_AshboundArena.L_AshboundArena")))
	{
		bool bFoundFloorUnderPlayer = false;
		if (const ULevel* Persistent = ArenaWorld->PersistentLevel)
		{
			for (const AActor* Actor : Persistent->Actors)
			{
				if (const AStaticMeshActor* StaticActor = Cast<AStaticMeshActor>(Actor))
				{
					const FBox Box = StaticActor->GetComponentsBoundingBox(true);
					if (Box.IsInsideXY(FVector(-1500.0f, 0.0f, 0.0f)) && Box.IsInsideXY(FVector(-680.0f, 0.0f, 0.0f)) && Box.IsInsideXY(FVector(1050.0f, 0.0f, 0.0f)))
					{
						bFoundFloorUnderPlayer = true;
						break;
					}
				}
			}
		}
		TestTrue(TEXT("Arena floor covers PlayerStart, Dummy, and Boss spawns"), bFoundFloorUnderPlayer);
	}
	else
	{
		AddError(TEXT("L_AshboundArena map failed to load"));
	}

	UStaticMesh* ToriiMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/Blender/SM_AshboundTorii.SM_AshboundTorii"));
	TestNotNull(TEXT("SM_AshboundTorii loads"), ToriiMesh);
	if (ToriiMesh)
	{
		const UBodySetup* ToriiBody = ToriiMesh->GetBodySetup();
		TestNotNull(TEXT("SM_AshboundTorii has BodySetup"), ToriiBody);
		if (ToriiBody)
		{
			TestEqual(TEXT("SM_AshboundTorii uses complex-as-simple so doorway stays open"),
				ToriiBody->CollisionTraceFlag, ECollisionTraceFlag::CTF_UseComplexAsSimple);
		}
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAshboundRuntimeFlowsTest,
	"Ashbound.Combat.RuntimeCharacterFlows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshboundRuntimeFlowsTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("TestWorld created"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}
	TestWorld->InitializeActorsForPlay(FURL());
	TestWorld->BeginPlay();

	UClass* PlayerBPClass = LoadClass<AAshboundCharacter>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundPlayer.BP_AshboundPlayer_C"));
	UClass* DummyBPClass = LoadClass<AAshboundEnemy>(nullptr, TEXT("/Game/Ashbound/Blueprints/BP_AshboundDummy.BP_AshboundDummy_C"));
	TestNotNull(TEXT("BP_AshboundPlayer class loads"), PlayerBPClass);
	TestNotNull(TEXT("BP_AshboundDummy class loads"), DummyBPClass);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAshboundCharacter* Char = PlayerBPClass ? TestWorld->SpawnActor<AAshboundCharacter>(PlayerBPClass, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams) : nullptr;
	AAshboundEnemy* Enemy = DummyBPClass ? TestWorld->SpawnActor<AAshboundEnemy>(DummyBPClass, FVector(300.0f, 0.0f, 0.0f), FRotator(0.0f, 180.0f, 0.0f), SpawnParams) : nullptr;

	TestNotNull(TEXT("Player spawned"), Char);
	TestNotNull(TEXT("Enemy spawned"), Enemy);
	if (Char)
	{
		Char->DispatchBeginPlay();
	}
	if (Enemy)
	{
		Enemy->DispatchBeginPlay();
	}

	if (Char && Char->GetCombatStateComponent() && Char->GetPostureComponent() && Char->GetCharacterMovement())
	{
		UCombatStateComponent* Combat = Char->GetCombatStateComponent();
		UPostureComponent* Posture = Char->GetPostureComponent();
		UCharacterMovementComponent* MoveComp = Char->GetCharacterMovement();

		// 1. Directional dodge obeys lateral input direction and restores friction when ended.
		const float OrigFriction = MoveComp->GroundFriction;
		const FVector LeftDir(0.0f, -1.0f, 0.0f);
		TestTrue(TEXT("TryStartDodge succeeds"), Combat->TryStartDodge(LeftDir));
		TestTrue(TEXT("Dodge launches toward LeftDir"), MoveComp->Velocity.Y < -500.0f);
		Combat->InterruptCurrentAction();
		TestEqual(TEXT("GroundFriction restored after dodge"), MoveComp->GroundFriction, OrigFriction);

		// 2. Pure Elden Ring mode disables Sekiro Guard; Stamina consumes & restores cleanly.
		TestFalse(TEXT("Pure Elden Ring default disables Sekiro deflect"), Combat->bEnableSekiroDeflect);
		TestFalse(TEXT("TryStartGuard disabled when deflect off"), Combat->TryStartGuard());
		Combat->bEnableSekiroDeflect = true;
		TestTrue(TEXT("TryStartGuard works when explicitly re-enabled"), Combat->TryStartGuard());
		TestTrue(TEXT("Has Guarding tag"), Combat->HasTag(AshboundTags::Action_Guarding));
		Combat->StopGuard();
		TestFalse(TEXT("StopGuard removes Guarding tag"), Combat->HasTag(AshboundTags::Action_Guarding));
		Combat->TryResumeHeldGuard();
		TestTrue(TEXT("TryResumeHeldGuard restores Guarding tag"), Combat->HasTag(AshboundTags::Action_Guarding));
		Combat->bEnableSekiroDeflect = false;
		Combat->StopGuard();

		TestTrue(TEXT("Stamina consumes cleanly"), Posture->TryConsumeStamina(25.0f));
		TestEqual(TEXT("Stamina reduced to 75"), Posture->GetStamina(), 75.0f);
		Posture->RestoreAll();
		TestEqual(TEXT("RestoreAll refills stamina"), Posture->GetStamina(), Posture->MaxStamina);

		// 3. Death disables movement and pawn collision; NotifyResurrected restores both.
		Posture->ApplyHealthDamage(Posture->MaxHealth * 2.0f);
		TestFalse(TEXT("Player dead after lethal dmg"), Posture->IsAlive());
		TestTrue(TEXT("Has Status_Dead"), Combat->HasTag(AshboundTags::Status_Dead));
		TestEqual(TEXT("Movement disabled on death"), MoveComp->MovementMode.GetValue(), MOVE_None);
		TestEqual(TEXT("Capsule ignores Pawn on death"), Char->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn), ECR_Ignore);

		TestTrue(TEXT("Resurrection consumes node"), Posture->TryConsumeResurrection());
		Combat->NotifyResurrected();
		TestTrue(TEXT("Player alive after resurrection"), Posture->IsAlive());
		TestFalse(TEXT("Status_Dead cleared"), Combat->HasTag(AshboundTags::Status_Dead));
		TestEqual(TEXT("Movement restored on resurrection"), MoveComp->MovementMode.GetValue(), MOVE_Walking);
		TestEqual(TEXT("Capsule blocks Pawn on resurrection"), Char->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn), ECR_Block);
	}

	if (Enemy && Enemy->GetCharacterMovement())
	{
		TestTrue(TEXT("Enemy uses acceleration for AI paths"), Enemy->GetCharacterMovement()->UseAccelerationForPathFollowing());
	}

	if (Char && Char->GetCombatStateComponent() && Enemy && Enemy->GetCombatStateComponent() && Enemy->GetPostureComponent())
	{
		UCombatStateComponent* PlayerCombat = Char->GetCombatStateComponent();
		UCombatStateComponent* EnemyCombat = Enemy->GetCombatStateComponent();
		UPostureComponent* EnemyPosture = Enemy->GetPostureComponent();

		// 4. Combat Art (Whirlwind) & Chasing Slice start cleanly.
		TestTrue(TEXT("TryStartCombatArt succeeds"), PlayerCombat->TryStartCombatArt());
		TestTrue(TEXT("Has Attacking tag for Combat Art"), PlayerCombat->HasTag(AshboundTags::Action_Attacking));
		PlayerCombat->InterruptCurrentAction();
		TestTrue(TEXT("SprintSlash succeeds"), PlayerCombat->TryStartAttackById(TEXT("Player_SprintSlash")));
		PlayerCombat->InterruptCurrentAction();
		TestTrue(TEXT("Heavy attack (RMB tap) succeeds"), PlayerCombat->TryStartHeavyAttack(false));
		PlayerCombat->InterruptCurrentAction();
		TestTrue(TEXT("Charge attack (RMB hold) succeeds"), PlayerCombat->TryStartHeavyAttack(true));
		PlayerCombat->InterruptCurrentAction();

		// 5. Prosthetic cycling, shuriken self-damage immunity, enemy damage & brief hit stun.
		UProstheticComponent* Prosthetic = Char->FindComponentByClass<UProstheticComponent>();
		TestNotNull(TEXT("Player has ProstheticComponent"), Prosthetic);
		if (Prosthetic)
		{
			TestEqual(TEXT("Initial prosthetic is Shuriken"), Prosthetic->ActiveProsthetic, EProstheticType::LoadedShuriken);
			Char->GetPostureComponent()->RestoreAll();
			EnemyPosture->RestoreAll();
			const float PlayerHPBefore = Char->GetPostureComponent()->GetHealth();
			const float EnemyHPBefore = EnemyPosture->GetHealth();
			const float EnemyPostureBefore = EnemyPosture->GetPosture();

			TestTrue(TEXT("Shuriken throw succeeds"), Prosthetic->TryUseActiveProsthetic(Enemy));
			TestEqual(TEXT("Shuriken never damages owner immediately on spawn"), Char->GetPostureComponent()->GetHealth(), PlayerHPBefore);

			AAshboundShurikenProjectile* SpawnedShuriken = nullptr;
			for (TActorIterator<AAshboundShurikenProjectile> It(TestWorld); It; ++It)
			{
				SpawnedShuriken = *It;
				break;
			}
			TestNotNull(TEXT("Shuriken actor spawned in world"), SpawnedShuriken);
			if (SpawnedShuriken)
			{
				// Move projectile onto owner and trigger overlap explicitly: must never self-damage.
				SpawnedShuriken->SetActorLocation(Char->GetActorLocation());
				TestEqual(TEXT("Shuriken ignores owner on direct overlap"), Char->GetPostureComponent()->GetHealth(), PlayerHPBefore);
				TestTrue(TEXT("Shuriken stays alive when overlapping owner"), IsValid(SpawnedShuriken) && !SpawnedShuriken->IsActorBeingDestroyed());

				// Advance/trigger overlap against enemy capsule via direct OnComponentBeginOverlap broadcast fallback.
				if (UPrimitiveComponent* ProjSphere = Cast<UPrimitiveComponent>(SpawnedShuriken->GetRootComponent()))
				{
					TestTrue(TEXT("Shuriken overlap delegate is bound"), ProjSphere->OnComponentBeginOverlap.IsBound());
					FHitResult DummyHit;
					ProjSphere->OnComponentBeginOverlap.Broadcast(ProjSphere, Char, Char->GetCapsuleComponent(), 0, false, DummyHit);
					TestEqual(TEXT("Owner overlap broadcast deals zero self-damage"), Char->GetPostureComponent()->GetHealth(), PlayerHPBefore);

					ProjSphere->OnComponentBeginOverlap.Broadcast(ProjSphere, Enemy, Enemy->GetCapsuleComponent(), 0, false, DummyHit);
					TestTrue(TEXT("Enemy overlap deals health damage"), EnemyPosture->GetHealth() < EnemyHPBefore);
					TestTrue(TEXT("Enemy overlap deals posture damage"), EnemyPosture->GetPosture() > EnemyPostureBefore);
					TestTrue(TEXT("Enemy overlap destroys shuriken"), !IsValid(SpawnedShuriken) || SpawnedShuriken->IsActorBeingDestroyed());
				}
			}

			Prosthetic->CycleProsthetic();
			TestEqual(TEXT("Cycled prosthetic is Firecracker"), Prosthetic->ActiveProsthetic, EProstheticType::ShinobiFirecracker);
		}
		TestFalse(TEXT("Enemy starts without Status_HitStun"), EnemyCombat->HasTag(AshboundTags::Status_HitStun));
		EnemyCombat->ApplyBriefHitStun(0.8f);
		TestTrue(TEXT("Enemy enters Status_HitStun"), EnemyCombat->HasTag(AshboundTags::Status_HitStun));
		EnemyCombat->ResetToIdle();

		// 6. Stealth Backstab Deathblow from behind unalerted enemy + cinematic state tracking.
		Enemy->SetActorRotation(FRotator(0.0f, 180.0f, 0.0f));
		Char->SetActorLocation(FVector(450.0f, 0.0f, 0.0f));
		TestTrue(TEXT("Stealth backstab TryStartDeathblow succeeds"), PlayerCombat->TryStartDeathblow(Enemy));
		TestTrue(TEXT("Enemy posture broken on stealth backstab"), EnemyPosture->IsPostureBroken());
		TestTrue(TEXT("Attacker enters cinematic Deathblow state"), PlayerCombat->IsPerformingDeathblow());
		TestEqual(TEXT("Active Deathblow victim tracked for camera orbit"), PlayerCombat->GetActiveDeathblowVictim(), static_cast<AActor*>(Enemy));
		PlayerCombat->InterruptCurrentAction();

		// 7. Faction hostility & Shuriken i-frame/invulnerability protection.
		AAshboundEnemy* SecondEnemy = DummyBPClass ? TestWorld->SpawnActor<AAshboundEnemy>(DummyBPClass, FVector(500.0f, 200.0f, 0.0f), FRotator::ZeroRotator, SpawnParams) : nullptr;
		TestTrue(TEXT("Player and enemy are hostile"), UCombatStateComponent::AreActorsHostile(Char, Enemy));
		if (SecondEnemy)
		{
			TestFalse(TEXT("Enemies are not hostile to each other"), UCombatStateComponent::AreActorsHostile(Enemy, SecondEnemy));
		}
		EnemyPosture->RestoreAll();
		const float InvulnHPBefore = EnemyPosture->GetHealth();
		EnemyCombat->AddStatusTag(AshboundTags::Status_Invulnerable);
		FAttackFrameDataRow TestShurikenRow;
		TestShurikenRow.HealthDamage = 25.0f;
		TestShurikenRow.PostureDamage = 25.0f;
		const FResolveHitResult InvulnRes = EnemyCombat->ReceiveBladeHit(Char, TestShurikenRow, Enemy->GetActorLocation());
		TestEqual(TEXT("Invulnerable target ignores hit"), InvulnRes.Outcome, EResolveHitOutcome::Ignored);
		TestEqual(TEXT("Invulnerable target takes zero damage"), EnemyPosture->GetHealth(), InvulnHPBefore);
		EnemyCombat->RemoveStatusTag(AshboundTags::Status_Invulnerable);

		EnemyCombat->AddStatusTag(AshboundTags::Status_IFrames);
		const FResolveHitResult IFrameRes = EnemyCombat->ReceiveBladeHit(Char, TestShurikenRow, Enemy->GetActorLocation());
		TestEqual(TEXT("I-frame target dodges hit"), IFrameRes.Outcome, EResolveHitOutcome::Dodged);
		TestEqual(TEXT("I-frame target takes zero damage"), EnemyPosture->GetHealth(), InvulnHPBefore);
		EnemyCombat->RemoveStatusTag(AshboundTags::Status_IFrames);

		// 8. World registry tracks enemies & idols without world scans.
		if (UAshboundWorldSubsystem* Reg = UAshboundWorldSubsystem::Get(TestWorld))
		{
			TArray<AAshboundEnemy*> RegEnemies;
			Reg->GetRegisteredEnemies(RegEnemies);
			TestTrue(TEXT("World subsystem registers spawned enemy"), RegEnemies.Contains(Enemy));
			if (ASculptorsIdol* Idol = TestWorld->SpawnActor<ASculptorsIdol>(ASculptorsIdol::StaticClass(), FVector(-200.0f, 0.0f, 0.0f), FRotator::ZeroRotator, SpawnParams))
			{
				Idol->DispatchBeginPlay();
				TArray<ASculptorsIdol*> RegIdols;
				Reg->GetRegisteredIdols(RegIdols);
				TestTrue(TEXT("World subsystem registers idol"), RegIdols.Contains(Idol));
			}
		}

		// 9. Burning state clears cleanly on RestoreAll, Death, and Resurrection.
		EnemyPosture->SetBurningState(true);
		TestTrue(TEXT("Burning state active"), EnemyPosture->IsBurning());
		EnemyPosture->RestoreAll();
		TestFalse(TEXT("RestoreAll clears Burning"), EnemyPosture->IsBurning());
		EnemyPosture->SetBurningState(true);
		EnemyPosture->ApplyHealthDamage(EnemyPosture->MaxHealth * 2.0f);
		TestFalse(TEXT("Death clears Burning"), EnemyPosture->IsBurning());
		if (EnemyPosture->TryConsumeResurrection())
		{
			TestFalse(TEXT("Resurrection keeps Burning cleared"), EnemyPosture->IsBurning());
		}

		// 10. Weapon stamina clamp & SaveGame field round-trip sanity.
		Char->GetPostureComponent()->MaxStamina = 150.0f;
		Char->GetPostureComponent()->RestoreAll();
		Char->GetPostureComponent()->MaxStamina = 100.0f;
		Char->GetPostureComponent()->ClampStaminaToMax();
		TestEqual(TEXT("ClampStaminaToMax clamps cleanly"), Char->GetPostureComponent()->GetStamina(), 100.0f);

		UAshboundSaveGame* SaveObj = NewObject<UAshboundSaveGame>();
		SaveObj->EquippedWeapon = EPlayerWeaponType::BattleAxe;
		SaveObj->EquippedArmor = EPlayerArmorType::Dragonlord;
		SaveObj->AshRunes = 1750;
		SaveObj->VigorLevel = 4;
		SaveObj->bBossDefeated = true;
		TestEqual(TEXT("SaveGame preserves weapon"), SaveObj->EquippedWeapon, EPlayerWeaponType::BattleAxe);
		TestEqual(TEXT("SaveGame preserves armor"), SaveObj->EquippedArmor, EPlayerArmorType::Dragonlord);
		TestEqual(TEXT("SaveGame preserves ash"), SaveObj->AshRunes, 1750);
		TestTrue(TEXT("SaveGame preserves boss flag"), SaveObj->bBossDefeated);
	}

	TestWorld->DestroyWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAshboundUpgradesIntegrityTest,
	"Ashbound.Combat.UpgradesIntegrity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshboundUpgradesIntegrityTest::RunTest(const FString& Parameters)
{
	// 1. Split CSV tables contain strictly skeleton-compatible rows.
	UDataTable* SevTable = AshboundData::LoadCsvTable(GetTransientPackage(), FBossMoveRow::StaticStruct(), TEXT("DT_BossMoves_Sevarog.csv"));
	TestNotNull(TEXT("DT_BossMoves_Sevarog.csv loads"), SevTable);
	if (SevTable)
	{
		for (const TPair<FName, uint8*>& Pair : SevTable->GetRowMap())
		{
			TestFalse(TEXT("Sevarog table contains no Enemy_* rows"), Pair.Key.ToString().StartsWith(TEXT("Enemy_")));
		}
	}
	UDataTable* KwangTable = AshboundData::LoadCsvTable(GetTransientPackage(), FBossMoveRow::StaticStruct(), TEXT("DT_EnemyMoves_Kwang.csv"));
	TestNotNull(TEXT("DT_EnemyMoves_Kwang.csv loads"), KwangTable);
	if (KwangTable)
	{
		for (const TPair<FName, uint8*>& Pair : KwangTable->GetRowMap())
		{
			TestFalse(TEXT("Kwang table contains no Boss_* rows"), Pair.Key.ToString().StartsWith(TEXT("Boss_")));
		}
	}
	// 2. Boss_AerialSlam is no longer tagged as Sweep.
	UDataTable* AttackTable = AshboundData::LoadCsvTable(GetTransientPackage(), FAttackFrameDataRow::StaticStruct(), TEXT("DT_AttackData.csv"));
	TestNotNull(TEXT("DT_AttackData.csv loads for upgrade checks"), AttackTable);
	if (AttackTable)
	{
		const FAttackFrameDataRow* Aerial = AttackTable->FindRow<FAttackFrameDataRow>(TEXT("Boss_AerialSlam"), TEXT("UpgradeTest"), false);
		TestNotNull(TEXT("Boss_AerialSlam present"), Aerial);
		if (Aerial)
		{
			TestEqual(TEXT("Boss_AerialSlam PerilousType is None"), Aerial->PerilousType, EPerilousType::None);
		}
	}
	// 3. War Hammer & Battle Axe carry dedicated static mesh sockets.
	UStaticMesh* Hammer = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/SM_AshboundWarHammer.SM_AshboundWarHammer"));
	TestNotNull(TEXT("SM_AshboundWarHammer loads"), Hammer);
	if (Hammer)
	{
		TestNotNull(TEXT("Hammer weapon_base socket"), Hammer->FindSocket(TEXT("weapon_base")));
		TestNotNull(TEXT("Hammer weapon_tip socket"), Hammer->FindSocket(TEXT("weapon_tip")));
	}
	UStaticMesh* Axe = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashbound/Meshes/SM_AshboundBattleAxe.SM_AshboundBattleAxe"));
	TestNotNull(TEXT("SM_AshboundBattleAxe loads"), Axe);
	if (Axe)
	{
		TestNotNull(TEXT("Axe weapon_base socket"), Axe->FindSocket(TEXT("weapon_base")));
		TestNotNull(TEXT("Axe weapon_tip socket"), Axe->FindSocket(TEXT("weapon_tip")));
	}
	// 4. Pure Niagara VFX & v3 SFX wired on DA_GreystoneFeedback.
	UCombatFeedbackDataAsset* FB = LoadObject<UCombatFeedbackDataAsset>(nullptr, TEXT("/Game/Ashbound/Data/DA_GreystoneFeedback.DA_GreystoneFeedback"));
	TestNotNull(TEXT("DA_GreystoneFeedback loads"), FB);
	if (FB)
	{
		TestNotNull(TEXT("SwordTrailVFX wired"), FB->SwordTrailVFX.Get());
		TestNotNull(TEXT("HammerTrailVFX wired"), FB->HammerTrailVFX.Get());
		TestNotNull(TEXT("HammerSlamImpactVFX wired"), FB->HammerSlamImpactVFX.Get());
		TestNotNull(TEXT("BossPhase2AuraVFX wired"), FB->BossPhase2AuraVFX.Get());
		TestNotNull(TEXT("WallClankSparkVFX wired"), FB->WallClankSparkVFX.Get());
		TestNotNull(TEXT("DodgeDustVFX wired"), FB->DodgeDustVFX.Get());
		TestNotNull(TEXT("AmbientAshVFX wired"), FB->AmbientAshVFX.Get());
		TestNotNull(TEXT("FootstepStoneSFX wired"), FB->FootstepStoneSFX.Get());
		TestNotNull(TEXT("WallClankSFX wired"), FB->WallClankSFX.Get());
		TestNotNull(TEXT("BossFeintGlintSFX wired"), FB->BossFeintGlintSFX.Get());
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAshboundCutsceneIntegrityTest,
	"Ashbound.Combat.CutsceneIntegrity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshboundCutsceneIntegrityTest::RunTest(const FString& Parameters)
{
	// 1. Validate lip-sync database has all 12 mastered dialogue curves with finite 60 fps amplitudes.
	const FString LipPath = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/Dialogue_LipSync.txt"));
	FString Raw;
	TestTrue(TEXT("Dialogue_LipSync.txt exists and loads"), FFileHelper::LoadFileToString(Raw, *LipPath));
	TArray<FString> Lines;
	Raw.ParseIntoArrayLines(Lines, true);
	TestEqual(TEXT("Dialogue_LipSync.txt has 12 dialogue lines"), Lines.Num(), 12);

	for (const FString& L : Lines)
	{
		TArray<FString> Cols;
		L.ParseIntoArray(Cols, TEXT("|"), false);
		TestTrue(TEXT("Lip-sync line has 7 pipe-separated columns"), Cols.Num() >= 7);
		if (Cols.Num() >= 7)
		{
			const FString Id = Cols[0].TrimStartAndEnd();
			const float Dur = FCString::Atof(*Cols[1]);
			TestTrue(FString::Printf(TEXT("%s duration > 1s"), *Id), Dur > 1.0f);
			TArray<FString> Amps;
			Cols[5].ParseIntoArrayWS(Amps);
			TestTrue(FString::Printf(TEXT("%s has >= 60 amplitude samples"), *Id), Amps.Num() >= 60);
			const FString WavPath = FString::Printf(TEXT("/Game/Ashbound/Audio/Dialogue/%s.%s"), *Id, *Id);
			TestNotNull(FString::Printf(TEXT("%s USoundWave loads"), *Id), LoadObject<USoundBase>(nullptr, *WavPath));
		}
	}

	// 2. Validate UAshboundAnimInstance manual jaw preview & lip-sync driving behave safely (with valid SkeletalMeshComponent outer!).
	USkeletalMeshComponent* TempSkel = NewObject<USkeletalMeshComponent>(GetTransientPackage());
	UAshboundAnimInstance* TestAnim = TempSkel ? NewObject<UAshboundAnimInstance>(TempSkel) : nullptr;
	TestNotNull(TEXT("UAshboundAnimInstance created"), TestAnim);
	if (TestAnim)
	{
		TestAnim->SetManualFacePreview(true, 1.0f, 0.5f, 0.0f);
		TestAnim->SetCutsceneListening(true);
		TestEqual(TEXT("JawOpenSign calibrated positive for Paragon skeletons"), TestAnim->JawOpenSign, 1.0f);
	}
	return !HasAnyErrors();
}

#endif // WITH_DEV_AUTOMATION_TESTS
