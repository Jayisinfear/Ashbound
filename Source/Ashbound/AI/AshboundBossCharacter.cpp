#include "AI/AshboundBossCharacter.h"
#include "AI/CombatAIComponent.h"
#include "Animation/AshboundAnimNotifies.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/PostureComponent.h"
#include "Combat/WeaponTraceComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Misc/PackageName.h"
#include "TimerManager.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Combat/AshboundCameraShake.h"
#include "Combat/AshboundGameplayTags.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PointLight.h"
#include "AshboundPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Ashbound.h"

namespace
{
	/** Safely loads an optional montage without logging missing-package warnings when dynamic assets aren't generated yet. */
	UAnimMontage* TryLoadOptionalMontage(const TCHAR* ObjectPath, UAnimMontage* FallbackMontage)
	{
		if (ObjectPath && *ObjectPath)
		{
			const FString PackagePath = FSoftObjectPath(ObjectPath).GetLongPackageName();
			if (!PackagePath.IsEmpty() && FPackageName::DoesPackageExist(PackagePath))
			{
				if (UAnimMontage* Loaded = LoadObject<UAnimMontage>(nullptr, ObjectPath))
				{
					return Loaded;
				}
			}
		}
		return FallbackMontage;
	}

	bool MontageHasWeaponTraceNotify(const UAnimMontage* Montage)
	{
		if (!Montage)
		{
			return false;
		}
		for (const FAnimNotifyEvent& Event : Montage->Notifies)
		{
			if (Event.NotifyStateClass && Event.NotifyStateClass->IsA<UANS_WeaponTrace>())
			{
				return true;
			}
		}
		return false;
	}

	FAttackFrameDataRow MakeBossAttackRow(
		FName AttackId,
		UAnimMontage* Montage,
		float PlayRate,
		float StartupSec,
		float LungeDistance,
		float HealthDamage,
		float PostureDamage,
		float BlockedPostureDamage,
		float DeflectedAttackerPostureDamage,
		float HitPushbackImpulse,
		float HitstopDuration,
		EPerilousType PerilousType,
		bool bBlockable,
		bool bDeflectable,
		bool bSuperArmor)
	{
		FAttackFrameDataRow Row;
		Row.AttackId = AttackId;
		Row.Montage = Montage;
		Row.MontageSection = NAME_None;
		Row.PlayRate = PlayRate;
		Row.StartupSec = StartupSec;
		Row.TrackingWindowSec = StartupSec * 0.72f;
		Row.CommitPointSec = StartupSec * 0.88f;
		Row.LungeDistance = LungeDistance;
		Row.HealthDamage = HealthDamage;
		Row.PostureDamage = PostureDamage;
		Row.BlockedHealthChip = (bBlockable ? 0.0f : 6.0f);
		Row.BlockedPostureDamage = BlockedPostureDamage;
		Row.DeflectedAttackerPostureDamage = DeflectedAttackerPostureDamage;
		Row.BlockedPushbackImpulse = HitPushbackImpulse * 1.18f;
		Row.HitPushbackImpulse = HitPushbackImpulse;
		Row.HitstopDuration = HitstopDuration;
		Row.PerilousType = PerilousType;
		Row.bBlockable = bBlockable;
		Row.bDeflectable = bDeflectable;
		Row.bCausesInterrupt = true;
		Row.bAttackerHasSuperArmor = bSuperArmor;
		return Row;
	}

	FBossMoveRow MakeBossMoveRow(
		FName AttackId,
		int32 MinPhase,
		int32 MaxPhase,
		float MinRange,
		float MaxRange,
		float Weight,
		float CooldownSec,
		bool bIsDelayedFeint = false)
	{
		FBossMoveRow Row;
		Row.AttackId = AttackId;
		Row.MinPhase = MinPhase;
		Row.MaxPhase = MaxPhase;
		Row.MinRange = MinRange;
		Row.MaxRange = MaxRange;
		Row.Weight = Weight;
		Row.CooldownSec = CooldownSec;
		Row.bRequiresPlayerGuarding = false;
		Row.bIsDelayedFeint = bIsDelayedFeint;
		return Row;
	}
}

AAshboundBossCharacter::AAshboundBossCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	if (GetCapsuleComponent())
	{
		GetCapsuleComponent()->InitCapsuleSize(46.0f, 104.0f);
		GetCapsuleComponent()->CanCharacterStepUpOn = ECB_No;
	}
	if (GetMesh())
	{
		GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -104.0f));
		GetMesh()->SetRelativeScale3D(FVector(1.08f, 1.08f, 1.08f));
	}
	if (PostureComp)
	{
		PostureComp->MaxHealth = 220.0f;
		PostureComp->MaxPosture = 160.0f;
		PostureComp->BasePostureRegenPerSec = 14.0f;
		PostureComp->MaxDeathblowNodes = 2;
	}
	if (CombatStateComp)
	{
		// Drive a clean grounded collapse instead of Sevarog's floating Death_front (which flips skirt bones skyward).
		CombatStateComp->bSkipDefaultDeathMontage = true;
	}
	if (CombatAIComp)
	{
		CombatAIComp->bIsFeelGauntletDummy = false;
		CombatAIComp->bAwaitEncounterActivation = true;
		CombatAIComp->DeflectReactionChance = 0.60f;
		CombatAIComp->BlockReactionChance = 0.25f;
		CombatAIComp->DecisionIntervalSec = 0.35f;
	}
}

void AAshboundBossCharacter::BeginPlay()
{
	Super::BeginPlay();
	// Any CapsuleSpawnDeltaZ applied before BeginPlay is already baked into InitialSpawnTransform.
	CapsuleSpawnDeltaZ = 0.0f;
	ApplyRimOverlay(0.14f);

	if (GetMesh())
	{
		if (ActiveRigType == EAshboundBossRigType::Sevarog)
		{
			HideUnwantedClothBones();
		}
		InitialMeshRelLocation = GetMesh()->GetRelativeLocation();
		InitialMeshRelRotation = GetMesh()->GetRelativeRotation();
		ActiveMeshScale = GetMesh()->GetRelativeScale3D().Z;
		bCapturedInitialMeshTransform = true;
	}
	if (PostureComp)
	{
		PostureComp->OnDeathblowNodesChanged.AddDynamic(this, &AAshboundBossCharacter::HandleDeathblowNodesChanged);
		PostureComp->OnActorDied.AddDynamic(this, &AAshboundBossCharacter::HandleBossDied);
	}
	if (bUseArenaStoryEffects) { CaptureArenaAtmosphere(); }
}

void AAshboundBossCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearFallbackBossTraceTimers();
	Super::EndPlay(EndPlayReason);
}

void AAshboundBossCharacter::ClearFallbackBossTraceTimers()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FallbackBossTraceStartHandle);
		World->GetTimerManager().ClearTimer(FallbackBossTraceEndHandle);
	}
}

void AAshboundBossCharacter::NotifyBossAttackStarted(FName AttackId)
{
	ClearFallbackBossTraceTimers();
	if (!AttacksNeedingFallbackTrace.Contains(AttackId) || !WeaponTraceComp || !CombatStateComp || !GetWorld())
	{
		return;
	}
	const float Startup = FallbackTraceStartupSec.Contains(AttackId)
		? FMath::Max(0.08f, FallbackTraceStartupSec[AttackId])
		: 0.28f;
	TWeakObjectPtr<AAshboundBossCharacter> WeakSelf(this);
	GetWorld()->GetTimerManager().SetTimer(FallbackBossTraceStartHandle, [WeakSelf, AttackId]()
	{
		if (!WeakSelf.IsValid() || !WeakSelf->CombatStateComp || !WeakSelf->WeaponTraceComp)
		{
			return;
		}
		if (WeakSelf->CombatStateComp->HasTag(AshboundTags::Action_Attacking) &&
			WeakSelf->CombatStateComp->GetActiveAttackId() == AttackId)
		{
			WeakSelf->CombatStateComp->MarkAttackCommitted();
			WeakSelf->WeaponTraceComp->BeginSwingTrace(AttackId);
		}
	}, Startup, false);

	GetWorld()->GetTimerManager().SetTimer(FallbackBossTraceEndHandle, [WeakSelf, AttackId]()
	{
		if (!WeakSelf.IsValid() || !WeakSelf->WeaponTraceComp)
		{
			return;
		}
		if (WeakSelf->WeaponTraceComp->IsSwingActive() && WeakSelf->WeaponTraceComp->GetActiveAttackId() == AttackId)
		{
			WeakSelf->WeaponTraceComp->EndSwingTrace();
		}
	}, Startup + 0.24f, false);
}

void AAshboundBossCharacter::HideUnwantedClothBones()
{
	if (ActiveRigType != EAshboundBossRigType::Sevarog)
	{
		return;
	}
	USkeletalMeshComponent* SkelMesh = GetMesh();
	if (!SkelMesh)
	{
		return;
	}
	// Hide unsimulated stiff cloth tendril chains on Sevarog skins so zero black spikes flare across the frame.
	for (const TCHAR* ClothBone : {
		TEXT("spine_cloth_bk_l_01"), TEXT("spine_cloth_bk_r_01"),
		TEXT("spine_cloth_fr_l_01"), TEXT("spine_cloth_fr_r_01"),
		TEXT("spine_cloth_l_01"), TEXT("spine_cloth_r_01"),
		TEXT("upperarm_cloth_l_01"), TEXT("upperarm_cloth_r_01"),
		TEXT("lowerarm_cloth_fr_l_01"), TEXT("lowerarm_cloth_fr_r_01"),
		TEXT("head_cloth_big_l_01"), TEXT("head_cloth_big_r_01"),
		TEXT("head_cloth_small_l_01"), TEXT("head_cloth_small_r_01") })
	{
		if (SkelMesh->GetBoneIndex(ClothBone) != INDEX_NONE)
		{
			SkelMesh->HideBoneByName(ClothBone, PBO_None);
		}
	}
}

void AAshboundBossCharacter::ApplyWeaponAttachment(const FGuardianBossProfile& Profile)
{
	USkeletalMeshComponent* SkelMesh = GetMesh();
	if (!SkelMesh)
	{
		return;
	}

	// Bosses never use AAshboundEnemy's inherited KatanaMeshComp; keep it unconditionally hidden.
	if (KatanaMeshComp)
	{
		KatanaMeshComp->SetHiddenInGame(true, true);
		KatanaMeshComp->SetVisibility(false, true);
	}

	auto ClearReplacementWeapon = [&]()
	{
		if (BossWeaponMeshComp)
		{
			BossWeaponMeshComp->SetHiddenInGame(true, true);
			BossWeaponMeshComp->SetVisibility(false, true);
			BossWeaponMeshComp->SetStaticMesh(nullptr);
			BossWeaponMeshComp->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		}
		if (WeaponTraceComp)
		{
			WeaponTraceComp->SetActiveWeaponMesh(nullptr);
		}
	};

	UStaticMesh* LoadedWeapon = Profile.WeaponMeshPath.IsValid()
		? Cast<UStaticMesh>(Profile.WeaponMeshPath.TryLoad())
		: nullptr;
	if (!LoadedWeapon)
	{
		ClearReplacementWeapon();
		return;
	}

	FName AttachSocket = Profile.WeaponSocketName;
	if (AttachSocket.IsNone() || !SkelMesh->DoesSocketExist(AttachSocket))
	{
		if (SkelMesh->DoesSocketExist(TEXT("FX_Sword_Bottom")))
		{
			AttachSocket = TEXT("FX_Sword_Bottom");
		}
		else if (SkelMesh->DoesSocketExist(TEXT("weapon_r")))
		{
			AttachSocket = TEXT("weapon_r");
		}
		else if (SkelMesh->DoesSocketExist(TEXT("hand_r")))
		{
			AttachSocket = TEXT("hand_r");
		}
		else
		{
			AttachSocket = NAME_None;
		}
	}

	if (AttachSocket.IsNone())
	{
		UE_LOG(LogAshbound, Warning, TEXT("Boss %s has no valid socket for %s; keeping built-in weapon."),
			*GetNameSafe(this), *LoadedWeapon->GetName());
		ClearReplacementWeapon();
		return;
	}

	if (!BossWeaponMeshComp)
	{
		BossWeaponMeshComp = NewObject<UStaticMeshComponent>(this, TEXT("BossWeaponMeshComp"));
		AddInstanceComponent(BossWeaponMeshComp);
		BossWeaponMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BossWeaponMeshComp->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		BossWeaponMeshComp->RegisterComponent();
	}

	BossWeaponMeshComp->SetStaticMesh(LoadedWeapon);
	BossWeaponMeshComp->AttachToComponent(SkelMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, AttachSocket);

	const FString WeaponName = LoadedWeapon->GetName();
	if (ActiveRigType == EAshboundBossRigType::Greystone)
	{
		// Hide Greystone's built-in sword & oversized shield ONLY after replacement weapon attaches cleanly.
		for (const TCHAR* NativeBone : { TEXT("sword_bottom"), TEXT("shield_inner"), TEXT("shield_outer") })
		{
			if (SkelMesh->GetBoneIndex(NativeBone) != INDEX_NONE)
			{
				SkelMesh->HideBoneByName(NativeBone, PBO_None);
			}
		}
		if (WeaponName.Contains(TEXT("WarHammer")))
		{
			BossWeaponMeshComp->SetRelativeLocation(FVector(0.0f, 0.0f, -12.0f));
			BossWeaponMeshComp->SetRelativeRotation(FRotator::ZeroRotator);
		}
		else if (WeaponName.Contains(TEXT("BattleAxe")))
		{
			BossWeaponMeshComp->SetRelativeLocation(FVector(0.0f, 0.0f, -10.0f));
			BossWeaponMeshComp->SetRelativeRotation(FRotator(0.0f, 180.0f, 0.0f));
		}
	}
	else if (ActiveRigType == EAshboundBossRigType::Kwang)
	{
		if (SkelMesh->GetBoneIndex(TEXT("weapon_r")) != INDEX_NONE)
		{
			SkelMesh->HideBoneByName(TEXT("weapon_r"), PBO_None);
		}
		BossWeaponMeshComp->SetRelativeLocation(FVector::ZeroVector);
		BossWeaponMeshComp->SetRelativeRotation(FRotator::ZeroRotator);
	}

	BossWeaponMeshComp->SetHiddenInGame(false, true);
	BossWeaponMeshComp->SetVisibility(true, true);
	if (WeaponTraceComp)
	{
		WeaponTraceComp->SetActiveWeaponMesh(BossWeaponMeshComp);
		WeaponTraceComp->FallbackBladeLength = WeaponName.Contains(TEXT("WarHammer")) ? 145.0f : 132.0f;
	}
}

void AAshboundBossCharacter::ConfigureRigCombatTables(EAshboundBossRigType RigType)
{
	AttacksNeedingFallbackTrace.Empty();
	FallbackTraceStartupSec.Empty();

	if (RigType == EAshboundBossRigType::Sevarog)
	{
		return;
	}

	// Copy base DT_AttackData rows so any AttackId baked inside montage ANS_WeaponTrace notifies
	// (e.g. Player_Light_*, Player_HeavyAttack, Enemy_Slash_*) still resolves to real damage & posture!
	UDataTable* AttackTable = NewObject<UDataTable>(this, NAME_None, RF_Transient);
	AttackTable->RowStruct = FAttackFrameDataRow::StaticStruct();
	const UDataTable* BaseAttacks = (CombatStateComp && CombatStateComp->AttackDataTable)
		? CombatStateComp->AttackDataTable.Get()
		: AshboundData::LoadCsvTable(this, FAttackFrameDataRow::StaticStruct(), TEXT("DT_AttackData.csv"));
	if (BaseAttacks && BaseAttacks->GetRowStruct() == FAttackFrameDataRow::StaticStruct())
	{
		for (const TPair<FName, uint8*>& Pair : BaseAttacks->GetRowMap())
		{
			if (const FAttackFrameDataRow* Src = reinterpret_cast<const FAttackFrameDataRow*>(Pair.Value))
			{
				FAttackFrameDataRow Copy = *Src;
				// Give boss attacks light super-armor so bosses feel commanding rather than easily stunlocked.
				if (Pair.Key.ToString().StartsWith(TEXT("Player_Heavy")) ||
					Pair.Key.ToString().StartsWith(TEXT("Player_Charge")) ||
					Pair.Key.ToString().StartsWith(TEXT("Player_CombatArt")))
				{
					Copy.bAttackerHasSuperArmor = true;
				}
				AttackTable->AddRow(Pair.Key, Copy);
			}
		}
	}

	UDataTable* MoveTable = NewObject<UDataTable>(this, NAME_None, RF_Transient);
	MoveTable->RowStruct = FBossMoveRow::StaticStruct();

	auto RegisterAttackAndMove = [&](const FAttackFrameDataRow& AtkRow, const FBossMoveRow& MoveRow)
	{
		AttackTable->AddRow(AtkRow.AttackId, AtkRow);
		MoveTable->AddRow(MoveRow.AttackId, MoveRow);
		if (UAnimMontage* M = AtkRow.Montage.Get(); M && !MontageHasWeaponTraceNotify(M))
		{
			AttacksNeedingFallbackTrace.Add(AtkRow.AttackId);
			FallbackTraceStartupSec.Add(AtkRow.AttackId, AtkRow.StartupSec / FMath::Max(0.1f, AtkRow.PlayRate));
		}
	};

	if (RigType == EAshboundBossRigType::Kwang)
	{
		UAnimMontage* Slash1 = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Kwang/AM_KW_Slash_1.AM_KW_Slash_1"), nullptr);
		UAnimMontage* Slash2 = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Kwang/AM_KW_Slash_2.AM_KW_Slash_2"), Slash1);
		if (!Slash1) { Slash1 = Slash2; }

		UAnimMontage* ComboC = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Kwang/AM_KW_ComboC.AM_KW_ComboC"), Slash1);
		UAnimMontage* ComboD = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Kwang/AM_KW_ComboD.AM_KW_ComboD"), Slash2);
		UAnimMontage* AirSlam = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Kwang/AM_KW_AirSlam.AM_KW_AirSlam"), Slash2);
		UAnimMontage* ThrowQ = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Kwang/AM_KW_ThrowQ.AM_KW_ThrowQ"), Slash1);
		UAnimMontage* LightningR = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Kwang/AM_KW_LightningR.AM_KW_LightningR"), Slash2);
		UAnimMontage* HeavyRMB = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Kwang/AM_KW_HeavyRMB.AM_KW_HeavyRMB"), Slash1);

		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_KW_Slash_1"), Slash1, 1.05f, 0.24f, 145.0f, 22.0f, 18.0f, 24.0f, 36.0f, 230.0f, 0.056f, EPerilousType::None, true, true, false),
			MakeBossMoveRow(TEXT("Boss_KW_Slash_1"), 1, 2, 0.0f, 275.0f, 1.85f, 0.85f));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_KW_Slash_2"), Slash2, 1.08f, 0.22f, 155.0f, 24.0f, 20.0f, 26.0f, 38.0f, 245.0f, 0.058f, EPerilousType::None, true, true, false),
			MakeBossMoveRow(TEXT("Boss_KW_Slash_2"), 1, 2, 0.0f, 285.0f, 1.50f, 0.95f));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_KW_ComboC"), ComboC, 1.06f, 0.26f, 175.0f, 28.0f, 24.0f, 28.0f, 40.0f, 270.0f, 0.062f, EPerilousType::None, true, true, true),
			MakeBossMoveRow(TEXT("Boss_KW_ComboC"), 1, 2, 0.0f, 300.0f, 1.45f, 1.6f));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_KW_ComboD"), ComboD, 1.00f, 0.34f, 195.0f, 36.0f, 30.0f, 32.0f, 0.0f, 320.0f, 0.078f, EPerilousType::Sweep, false, false, true),
			MakeBossMoveRow(TEXT("Boss_KW_ComboD"), 1, 2, 0.0f, 305.0f, 1.15f, 2.8f));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_KW_AirSlam"), AirSlam, 1.02f, 0.36f, 310.0f, 42.0f, 36.0f, 38.0f, 0.0f, 360.0f, 0.088f, EPerilousType::None, false, true, true),
			MakeBossMoveRow(TEXT("Boss_KW_AirSlam"), 1, 2, 180.0f, 520.0f, 1.65f, 3.6f));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_KW_ThrowQ"), ThrowQ, 1.00f, 0.38f, 220.0f, 34.0f, 28.0f, 32.0f, 44.0f, 300.0f, 0.074f, EPerilousType::Thrust, false, true, true),
			MakeBossMoveRow(TEXT("Boss_KW_ThrowQ"), 1, 2, 120.0f, 430.0f, 1.25f, 3.2f));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_KW_LightningR"), LightningR, 0.96f, 0.44f, 180.0f, 46.0f, 40.0f, 42.0f, 0.0f, 380.0f, 0.094f, EPerilousType::Sweep, false, false, true),
			MakeBossMoveRow(TEXT("Boss_KW_LightningR"), 2, 2, 0.0f, 360.0f, 1.55f, 4.4f, /*bIsDelayedFeint=*/true));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_KW_HeavyRMB"), HeavyRMB, 0.94f, 0.42f, 200.0f, 38.0f, 34.0f, 38.0f, 48.0f, 340.0f, 0.082f, EPerilousType::None, true, true, true),
			MakeBossMoveRow(TEXT("Boss_KW_HeavyRMB"), 1, 2, 0.0f, 320.0f, 1.35f, 2.5f, /*bIsDelayedFeint=*/true));
	}
	else if (RigType == EAshboundBossRigType::Greystone)
	{
		UAnimMontage* HammerLight1 = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Greystone/AM_GS_Hammer_Light1.AM_GS_Hammer_Light1"), nullptr);
		UAnimMontage* HammerLight2 = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Greystone/AM_GS_Hammer_Light2.AM_GS_Hammer_Light2"), HammerLight1);
		UAnimMontage* HammerHeavy = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Greystone/AM_GS_Hammer_Heavy.AM_GS_Hammer_Heavy"), HammerLight2);
		UAnimMontage* HammerCharge = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Greystone/AM_GS_Hammer_Charge.AM_GS_Hammer_Charge"), HammerHeavy);
		UAnimMontage* Whirlwind = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Greystone/AM_GS_Whirlwind.AM_GS_Whirlwind"), HammerHeavy);
		UAnimMontage* ChargedThrust = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Greystone/AM_GS_ChargedThrust.AM_GS_ChargedThrust"), HammerHeavy);
		UAnimMontage* SprintSlash = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Greystone/AM_GS_SprintSlash.AM_GS_SprintSlash"), HammerLight1);
		UAnimMontage* HeavyAttack = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Greystone/AM_GS_HeavyAttack.AM_GS_HeavyAttack"), HammerHeavy);
		UAnimMontage* AxeHeavy = TryLoadOptionalMontage(TEXT("/Game/Ashbound/Animations/Montages/Greystone/AM_GS_Axe_Heavy.AM_GS_Axe_Heavy"), HammerHeavy);

		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_GS_Hammer_Light1"), HammerLight1, 0.94f, 0.34f, 150.0f, 28.0f, 26.0f, 30.0f, 40.0f, 280.0f, 0.072f, EPerilousType::None, true, true, true),
			MakeBossMoveRow(TEXT("Boss_GS_Hammer_Light1"), 1, 2, 0.0f, 290.0f, 1.75f, 1.0f));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_GS_Hammer_Light2"), HammerLight2, 0.98f, 0.30f, 165.0f, 32.0f, 30.0f, 34.0f, 42.0f, 300.0f, 0.078f, EPerilousType::None, true, true, true),
			MakeBossMoveRow(TEXT("Boss_GS_Hammer_Light2"), 1, 2, 0.0f, 295.0f, 1.45f, 1.2f));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_GS_Hammer_Heavy"), HammerHeavy, 0.92f, 0.44f, 190.0f, 44.0f, 42.0f, 46.0f, 52.0f, 380.0f, 0.092f, EPerilousType::None, true, true, true),
			MakeBossMoveRow(TEXT("Boss_GS_Hammer_Heavy"), 1, 2, 0.0f, 320.0f, 1.55f, 2.4f, /*bIsDelayedFeint=*/true));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_GS_Hammer_Charge"), HammerCharge, 0.88f, 0.56f, 240.0f, 54.0f, 52.0f, 54.0f, 0.0f, 440.0f, 0.105f, EPerilousType::Sweep, false, false, true),
			MakeBossMoveRow(TEXT("Boss_GS_Hammer_Charge"), 1, 2, 90.0f, 370.0f, 1.35f, 3.8f, /*bIsDelayedFeint=*/true));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_GS_Whirlwind"), Whirlwind, 1.00f, 0.40f, 195.0f, 42.0f, 46.0f, 44.0f, 0.0f, 380.0f, 0.088f, EPerilousType::Sweep, false, false, true),
			MakeBossMoveRow(TEXT("Boss_GS_Whirlwind"), 1, 2, 0.0f, 315.0f, 1.45f, 3.2f));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_GS_ChargedThrust"), ChargedThrust, 1.02f, 0.46f, 240.0f, 48.0f, 40.0f, 42.0f, 50.0f, 390.0f, 0.090f, EPerilousType::Thrust, false, true, true),
			MakeBossMoveRow(TEXT("Boss_GS_ChargedThrust"), 1, 2, 110.0f, 360.0f, 1.25f, 3.4f));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_GS_SprintSlash"), SprintSlash, 1.15f, 0.42f, 310.0f, 36.0f, 32.0f, 36.0f, 44.0f, 340.0f, 0.080f, EPerilousType::None, true, true, true),
			MakeBossMoveRow(TEXT("Boss_GS_SprintSlash"), 1, 2, 180.0f, 520.0f, 1.70f, 3.4f));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_GS_HeavyAttack"), HeavyAttack, 0.96f, 0.42f, 190.0f, 40.0f, 38.0f, 42.0f, 48.0f, 360.0f, 0.086f, EPerilousType::None, true, true, true),
			MakeBossMoveRow(TEXT("Boss_GS_HeavyAttack"), 1, 2, 0.0f, 310.0f, 1.35f, 2.5f));
		RegisterAttackAndMove(
			MakeBossAttackRow(TEXT("Boss_GS_Axe_Heavy"), AxeHeavy, 0.94f, 0.42f, 195.0f, 46.0f, 44.0f, 46.0f, 52.0f, 400.0f, 0.094f, EPerilousType::None, true, true, true),
			MakeBossMoveRow(TEXT("Boss_GS_Axe_Heavy"), 2, 2, 0.0f, 320.0f, 1.30f, 2.9f, /*bIsDelayedFeint=*/true));
	}

	RigAttackDataTable = AttackTable;
	RigMoveDataTable = MoveTable;
	if (CombatStateComp)
	{
		CombatStateComp->AttackDataTable = RigAttackDataTable;
	}
	if (CombatAIComp)
	{
		CombatAIComp->MoveDataTable = RigMoveDataTable;
	}
}

void AAshboundBossCharacter::ApplyRimOverlay(float IntensityMultiplier)
{
	if (!GuardianRimMaterial)
	{
		return;
	}
	if (!ActiveRimMaterial)
	{
		ActiveRimMaterial = UMaterialInstanceDynamic::Create(GuardianRimMaterial, this);
	}
	if (!ActiveRimMaterial)
	{
		return;
	}
	const FLinearColor ScaledRim(
		GuardianRimColor.R * IntensityMultiplier,
		GuardianRimColor.G * IntensityMultiplier,
		GuardianRimColor.B * IntensityMultiplier,
		GuardianRimColor.A);
	ActiveRimMaterial->SetVectorParameterValue(TEXT("RimColor"), ScaledRim);
	if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		SkelMesh->SetOverlayMaterial(ActiveRimMaterial);
	}
	if (USkeletalMeshComponent* BodyOverlay = GetVisualBodyMesh(); BodyOverlay && BodyOverlay->GetSkeletalMeshAsset())
	{
		BodyOverlay->SetOverlayMaterial(ActiveRimMaterial);
	}
}

void AAshboundBossCharacter::EnsureGuardianAuraLight()
{
	if (GuardianAuraLight || !GetMesh())
	{
		return;
	}
	USkeletalMeshComponent* SkelMesh = GetMesh();
	const FName AttachSocket = (SkelMesh->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE) ? FName(TEXT("pelvis")) : NAME_None;
	GuardianAuraLight = NewObject<UPointLightComponent>(this, TEXT("GuardianAuraLight"));
	AddInstanceComponent(GuardianAuraLight);
	GuardianAuraLight->SetupAttachment(SkelMesh, AttachSocket);
	GuardianAuraLight->SetRelativeLocation(FVector(0.0f, 0.0f, 20.0f));
	GuardianAuraLight->SetCastShadows(false);
	GuardianAuraLight->SetAttenuationRadius(340.0f);
	GuardianAuraLight->SetLightColor(Phase2AuraColor);
	GuardianAuraLight->SetIntensity(0.0f);
	GuardianAuraLight->RegisterComponent();
}

void AAshboundBossCharacter::UpdateAuraLightVisual()
{
	if (!GuardianAuraLight)
	{
		return;
	}
	GuardianAuraLight->SetLightColor(Phase2AuraColor);
	if (bBossDeathSequenceActive)
	{
		GuardianAuraLight->SetIntensity(0.0f);
		return;
	}
	const float BaseIntensity = bPhase2VisualsActive ? 1450.0f : 260.0f;
	const float AwakenBoost = (AwakenLightTimer > 0.0f) ? (1200.0f * FMath::Clamp(AwakenLightTimer / 1.2f, 0.0f, 1.0f)) : 0.0f;
	GuardianAuraLight->SetAttenuationRadius(bPhase2VisualsActive ? 460.0f : 320.0f);
	GuardianAuraLight->SetIntensity(BaseIntensity + AwakenBoost);
}

void AAshboundBossCharacter::ApplyGuardianVisualProfile(const FGuardianBossProfile& Profile)
{
	ActiveRigType = Profile.RigType;
	if (!Profile.DisplayName.IsEmpty())
	{
		BossDisplayName = Profile.DisplayName;
	}

	USkeletalMeshComponent* SkelMesh = GetMesh();
	if (SkelMesh)
	{
		if (Profile.SkinMesh)
		{
			SkelMesh->SetSkeletalMesh(Profile.SkinMesh, /*bReinitPose=*/true);
		}
		if (Profile.AnimBPClass.IsValid())
		{
			if (UClass* LoadedAnimBP = Profile.AnimBPClass.TryLoadClass<UAnimInstance>())
			{
				SkelMesh->SetAnimInstanceClass(LoadedAnimBP);
				SkelMesh->InitAnim(/*bForceReinit=*/true);
			}
		}
		SkelMesh->SetVisibility(true, true);
		SkelMesh->SetHiddenInGame(false, true);
		if (ActiveRigType == EAshboundBossRigType::Sevarog)
		{
			HideUnwantedClothBones();
		}

		const float NewScale = FMath::Clamp(Profile.MeshScale, 0.5f, 2.5f);
		ActiveMeshScale = NewScale;
		SkelMesh->SetRelativeScale3D(FVector(NewScale));

		// Ground each skeleton flush with the floor based on its authored boot/cloak proportions.
		if (UCapsuleComponent* Cap = GetCapsuleComponent())
		{
			const float OldHalfHeight = Cap->GetUnscaledCapsuleHalfHeight();
			float NewRadius = 46.0f;
			float NewHalfHeight = 104.0f;
			if (ActiveRigType == EAshboundBossRigType::Sevarog)
			{
				const float Ratio = FMath::Clamp(NewScale / 1.08f, 0.95f, 1.22f);
				NewRadius = FMath::RoundToFloat(46.0f * Ratio);
				NewHalfHeight = FMath::RoundToFloat(104.0f * Ratio);
			}
			else
			{
				// Kwang & Greystone boots sit exactly at Z = -96 at scale 1.0.
				const float Ratio = FMath::Clamp(NewScale, 0.95f, 1.35f);
				NewRadius = FMath::RoundToFloat(42.0f * FMath::Clamp(Ratio, 0.95f, 1.28f));
				NewHalfHeight = FMath::RoundToFloat(96.0f * Ratio);
			}
			Cap->SetCapsuleSize(NewRadius, NewHalfHeight, true);
			const float DeltaZ = NewHalfHeight - OldHalfHeight;
			if (!FMath::IsNearlyZero(DeltaZ))
			{
				CapsuleSpawnDeltaZ += DeltaZ;
				AddActorWorldOffset(FVector(0.0f, 0.0f, DeltaZ), false, nullptr, ETeleportType::TeleportPhysics);
			}
			SkelMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -NewHalfHeight));
		}

		InitialMeshRelLocation = SkelMesh->GetRelativeLocation();
		InitialMeshRelRotation = SkelMesh->GetRelativeRotation();
		bCapturedInitialMeshTransform = true;
	}

	if (CombatStateComp)
	{
		if (Profile.FeedbackDataPath.IsValid())
		{
			if (UCombatFeedbackDataAsset* LoadedFB = Cast<UCombatFeedbackDataAsset>(Profile.FeedbackDataPath.TryLoad()))
			{
				CombatStateComp->FeedbackData = LoadedFB;
			}
		}
		// Only Sevarog skips the default DeathMontage (to avoid upside-down Death_front); Kwang & Greystone use native death montages.
		CombatStateComp->bSkipDefaultDeathMontage = (ActiveRigType == EAshboundBossRigType::Sevarog);
	}

	ApplyWeaponAttachment(Profile);
	ConfigureRigCombatTables(ActiveRigType);

	if (Profile.RimMaterial)
	{
		GuardianRimMaterial = Profile.RimMaterial;
		ActiveRimMaterial = nullptr;
	}
	else if (!GuardianRimMaterial)
	{
		GuardianRimMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ashbound/World/M_GuardianRim.M_GuardianRim"));
	}
	GuardianRimColor = Profile.RimColor;
	Phase2AuraColor = Profile.Phase2AuraColor;
	BaseStage2Morph = FMath::Clamp(Profile.BaseStage2Morph, 0.0f, 1.0f);
	BaseStage3Morph = FMath::Clamp(Profile.BaseStage3Morph, 0.0f, 1.0f);
	Phase2Stage2Morph = FMath::Clamp(Profile.Phase2Stage2Morph, 0.0f, 1.0f);
	Phase2Stage3Morph = FMath::Clamp(Profile.Phase2Stage3Morph, 0.0f, 1.0f);

	ApplyRimOverlay(bPhase2VisualsActive ? 0.30f : 0.14f);
	EnsureGuardianAuraLight();
	UpdateAuraLightVisual();
	if (ActiveRigType == EAshboundBossRigType::Sevarog)
	{
		SetArmorMorphStage(bPhase2VisualsActive ? Phase2Stage2Morph : BaseStage2Morph,
			bPhase2VisualsActive ? Phase2Stage3Morph : BaseStage3Morph);
	}

	if (PostureComp && Profile.MaxHealth > 0.0f)
	{
		PostureComp->MaxHealth = Profile.MaxHealth;
		if (Profile.MaxPosture > 0.0f)
		{
			PostureComp->MaxPosture = Profile.MaxPosture;
		}
		PostureComp->RestoreAll();
	}

	if (CombatAIComp && Profile.CombatStyle != ECombatAIStyle::Auto)
	{
		const float ValidDecision = FMath::Max(Profile.DecisionIntervalSec, 0.05f);
		const float ValidDist = FMath::Max(Profile.PreferredCombatDist, 0.0f);
		const float ValidDeflect = FMath::Clamp(Profile.DeflectReactionChance, 0.0f, 1.0f);
		const float ValidBlock = FMath::Clamp(Profile.BlockReactionChance, 0.0f, 1.0f - ValidDeflect);
		ConfiguredDecisionIntervalSec = ValidDecision;
		CombatAIComp->CombatStyle = Profile.CombatStyle;
		CombatAIComp->PreferredCombatDist = ValidDist;
		CombatAIComp->DecisionIntervalSec = ValidDecision;
		CombatAIComp->DeflectReactionChance = ValidDeflect;
		CombatAIComp->BlockReactionChance = ValidBlock;
	}
}

void AAshboundBossCharacter::TriggerAwakenFlourish()
{
	AwakenLightTimer = 1.2f;
	EnsureGuardianAuraLight();
	UpdateAuraLightVisual();
	ApplyRimOverlay(0.26f);
	if (CombatStateComp && CombatStateComp->FeedbackData && GetWorld())
	{
		if (CombatStateComp->FeedbackData->AshEmbersVFX)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				GetWorld(),
				CombatStateComp->FeedbackData->AshEmbersVFX,
				GetActorLocation() + FVector(0.0f, 0.0f, 35.0f),
				FRotator::ZeroRotator,
				FVector(1.05f * FMath::Clamp(ActiveMeshScale / 1.08f, 0.9f, 1.35f)));
		}
	}
}

void AAshboundBossCharacter::CaptureArenaAtmosphere()
{
	if (bCapturedArenaAtmosphere || !GetWorld())
	{
		return;
	}
	if (AExponentialHeightFog* FogActor = Cast<AExponentialHeightFog>(UGameplayStatics::GetActorOfClass(GetWorld(), AExponentialHeightFog::StaticClass())))
	{
		if (UExponentialHeightFogComponent* FC = FogActor->GetComponent())
		{
			ArenaFogComp = FC;
			BaseFogDensity = FC->FogDensity;
			BaseFogColor = FC->FogInscatteringLuminance;
		}
	}
	if (ADirectionalLight* DirActor = Cast<ADirectionalLight>(UGameplayStatics::GetActorOfClass(GetWorld(), ADirectionalLight::StaticClass())))
	{
		if (UDirectionalLightComponent* DC = Cast<UDirectionalLightComponent>(DirActor->GetLightComponent()))
		{
			ArenaMoonLightComp = DC;
			BaseMoonIntensity = DC->Intensity;
		}
	}
	TArray<AActor*> PLs;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), APointLight::StaticClass(), PLs);
	for (AActor* A : PLs)
	{
		if (APointLight* PL = Cast<APointLight>(A); PL && PL->GetActorLocation().X > 600.0f)
		{
			if (UPointLightComponent* PLC = Cast<UPointLightComponent>(PL->GetLightComponent()))
			{
				const FLinearColor Col = PLC->GetLightColor();
				if (Col.B > Col.R + 0.05f)
				{
					ArenaMoonPoolComp = PLC;
					BaseMoonPoolColor = Col;
					BaseMoonPoolIntensity = PLC->Intensity;
					break;
				}
			}
		}
	}
	bCapturedArenaAtmosphere = ArenaFogComp.IsValid() || ArenaMoonLightComp.IsValid() || ArenaMoonPoolComp.IsValid();
}

void AAshboundBossCharacter::ApplyArenaAtmosphereBlend(float Alpha)
{
	const float A = FMath::Clamp(Alpha, 0.0f, 1.0f);
	if (UExponentialHeightFogComponent* FC = ArenaFogComp.Get())
	{
		FC->SetFogDensity(FMath::Lerp(BaseFogDensity, FMath::Max(BaseFogDensity * 2.1f, BaseFogDensity + 0.018f), A));
		FC->SetFogInscatteringColor(FMath::Lerp(BaseFogColor, FLinearColor(0.06f, 0.14f, 0.11f, 1.0f), A * 0.72f));
	}
	if (UDirectionalLightComponent* DC = ArenaMoonLightComp.Get())
	{
		DC->SetIntensity(FMath::Lerp(BaseMoonIntensity, BaseMoonIntensity * 0.62f, A));
	}
	if (UPointLightComponent* PLC = ArenaMoonPoolComp.Get())
	{
		PLC->SetLightColor(FMath::Lerp(BaseMoonPoolColor, FLinearColor(0.24f, 0.85f, 0.56f, 1.0f), A * 0.75f));
		PLC->SetIntensity(FMath::Lerp(BaseMoonPoolIntensity, BaseMoonPoolIntensity * 1.45f, A));
	}
}

void AAshboundBossCharacter::HandleBossDied(AActor* DeadActor)
{
	if (bBossDeathSequenceActive)
	{
		return;
	}
	bBossDeathSequenceActive = true;
	bBossDeathAnimPaused = false;
	bBossDeathSettleBurstDone = false;
	BossDeathElapsed = 0.0f;
	ClearFallbackBossTraceTimers();
	bPhase2AtmosphereActive = false;
	bPhase2VisualsActive = false;
	AwakenLightTimer = 0.0f;
	UpdateAuraLightVisual();
	if (Phase2AuraComp)
	{
		Phase2AuraComp->Deactivate();
	}

	if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		SkelMesh->bPauseAnims = false;
		if (CombatStateComp && CombatStateComp->FeedbackData)
		{
			// Only Sevarog overrides death with hunched Stun_Start collapse; Kwang & Greystone play native DeathMontage.
			if (ActiveRigType == EAshboundBossRigType::Sevarog)
			{
				if (UAnimInstance* AnimInst = SkelMesh->GetAnimInstance())
				{
					AnimInst->StopAllMontages(0.08f);
					if (UAnimMontage* CollapseAnim = CombatStateComp->FeedbackData->PostureBrokenMontage.Get())
					{
						AnimInst->Montage_Play(CollapseAnim, 0.72f);
					}
				}
			}
			if (GetWorld())
			{
				USoundAttenuation* Attn = CombatStateComp->FeedbackData->CombatAttenuation.Get();
				const float VolScale = CombatStateComp->SFXVolumeScale;
				if (CombatStateComp->FeedbackData->BossDeathSFX)
				{
					UGameplayStatics::PlaySoundAtLocation(GetWorld(), CombatStateComp->FeedbackData->BossDeathSFX, GetActorLocation(), 0.94f * VolScale, 1.0f, 0.0f, Attn);
				}
				if (CombatStateComp->FeedbackData->DeathEffortSFX)
				{
					UGameplayStatics::PlaySoundAtLocation(GetWorld(), CombatStateComp->FeedbackData->DeathEffortSFX, GetActorLocation(), 0.22f * VolScale, 0.96f, 0.0f, Attn);
				}
				if (CombatStateComp->FeedbackData->DeathblowVFX)
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), CombatStateComp->FeedbackData->DeathblowVFX, GetActorLocation() + FVector(0.0f, 0.0f, 30.0f));
				}
				else
				{
					if (CombatStateComp->FeedbackData->FleshHitVFX)
					{
						UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), CombatStateComp->FeedbackData->FleshHitVFX, GetActorLocation() + FVector(0.0f, 0.0f, 30.0f));
					}
					if (CombatStateComp->FeedbackData->HammerSlamImpactVFX)
					{
						UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), CombatStateComp->FeedbackData->HammerSlamImpactVFX, GetActorLocation() + FVector(0.0f, 0.0f, 20.0f), FRotator::ZeroRotator, FVector(0.85f));
					}
				}
			}
		}
	}
	if (bUseArenaStoryEffects && GetWorld())
	{
		if (AAshboundPlayerController* PC = Cast<AAshboundPlayerController>(GetWorld()->GetFirstPlayerController()))
		{
			PC->PlayFloatingVoiceBeat(TEXT("DLG_Death_Sev_ForNow"), BossDisplayName, FText::FromString(TEXT("For now...")), true);
		}
	}
}

void AAshboundBossCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (AwakenLightTimer > 0.0f)
	{
		AwakenLightTimer = FMath::Max(0.0f, AwakenLightTimer - DeltaSeconds);
		UpdateAuraLightVisual();
		if (AwakenLightTimer <= 0.0f)
		{
			ApplyRimOverlay(bPhase2VisualsActive ? 0.30f : 0.14f);
		}
	}

	// Smoothly blend Phase II moonlight-dim + emerald-ash fog atmosphere!
	const float TargetAtmo = bPhase2AtmosphereActive ? 1.0f : 0.0f;
	if (bCapturedArenaAtmosphere && !FMath::IsNearlyEqual(Phase2AtmosphereBlend, TargetAtmo, 0.005f))
	{
		Phase2AtmosphereBlend = FMath::FInterpTo(Phase2AtmosphereBlend, TargetAtmo, DeltaSeconds, bPhase2AtmosphereActive ? 1.8f : 1.1f);
		if (FMath::IsNearlyEqual(Phase2AtmosphereBlend, TargetAtmo, 0.005f))
		{
			Phase2AtmosphereBlend = TargetAtmo;
		}
		ApplyArenaAtmosphereBlend(Phase2AtmosphereBlend);
	}

	if (!bBossDeathSequenceActive || !GetMesh())
	{
		return;
	}

	BossDeathElapsed += DeltaSeconds;
	USkeletalMeshComponent* SkelMesh = GetMesh();

	// Kwang & Greystone play their native grounded death montages, then softly sink into ash.
	if (ActiveRigType != EAshboundBossRigType::Sevarog)
	{
		if (BossDeathElapsed >= 2.8f)
		{
			const float AshAlpha = FMath::Clamp((BossDeathElapsed - 2.8f) / 2.2f, 0.0f, 1.0f);
			FVector SinkLoc = InitialMeshRelLocation;
			SinkLoc.Z = InitialMeshRelLocation.Z - (165.0f * FMath::Clamp(ActiveMeshScale, 0.9f, 1.4f)) * AshAlpha;
			SkelMesh->SetRelativeLocation(SinkLoc);
			if (AshAlpha >= 1.0f)
			{
				SkelMesh->SetHiddenInGame(true, true);
				if (BossWeaponMeshComp)
				{
					BossWeaponMeshComp->SetHiddenInGame(true, true);
				}
				bBossDeathSequenceActive = false;
			}
		}
		return;
	}

	// Freeze the hunched kneel pose right at the bottom of Stun_Start before any blend-back to Idle/Death_front!
	if (!bBossDeathAnimPaused && BossDeathElapsed >= 1.25f)
	{
		SkelMesh->bPauseAnims = true;
		bBossDeathAnimPaused = true;
	}

	// Smoothly drop Sevarog down flush onto the stone flagstones so his lower wraith cloak tucks under Z=0
	// and bow his torso gently forward (~24 deg toward his front) — reads unmistakably as felled & dead.
	const float ScaleDrop = FMath::Clamp(ActiveMeshScale / 1.08f, 0.95f, 1.35f);
	const float DropAlpha = FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp(BossDeathElapsed / 1.95f, 0.0f, 1.0f), 2.1f);
	const float TiltAlpha = FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp((BossDeathElapsed - 0.35f) / 1.55f, 0.0f, 1.0f), 2.0f);

	FVector TargetLoc = InitialMeshRelLocation;
	TargetLoc.Z = InitialMeshRelLocation.Z - (76.0f * ScaleDrop) * DropAlpha;
	SkelMesh->SetRelativeLocation(TargetLoc);

	// Mesh faces +Y in local space (RelativeRotation Yaw=-90). Rotating +Roll bows him cleanly forward toward the ground.
	const FRotator BowOffset(0.0f, 0.0f, 24.0f * TiltAlpha);
	const FQuat FinalRot = FQuat(InitialMeshRelRotation) * FQuat(BowOffset);
	SkelMesh->SetRelativeRotation(FinalRot.Rotator());

	if (!bBossDeathSettleBurstDone && BossDeathElapsed >= 1.40f)
	{
		bBossDeathSettleBurstDone = true;
		if (CombatStateComp && CombatStateComp->FeedbackData && GetWorld())
		{
			if (CombatStateComp->FeedbackData->DeathblowVFX)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), CombatStateComp->FeedbackData->DeathblowVFX, GetActorLocation() - FVector(0.0f, 0.0f, 40.0f));
			}
			else if (CombatStateComp->FeedbackData->AshEmbersVFX)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), CombatStateComp->FeedbackData->AshEmbersVFX, GetActorLocation() - FVector(0.0f, 0.0f, 30.0f), FRotator::ZeroRotator, FVector(1.0f));
			}
		}
	}

	// Elden Ring Demigod Felled flourish: once settled, softly sink remains into ash so no stiff corpse blocks sightlines.
	if (BossDeathElapsed >= 3.8f)
	{
		const float AshAlpha = FMath::Clamp((BossDeathElapsed - 3.8f) / 2.2f, 0.0f, 1.0f);
		FVector SinkLoc = InitialMeshRelLocation;
		SinkLoc.Z = InitialMeshRelLocation.Z - (76.0f * ScaleDrop) - (150.0f * ScaleDrop) * AshAlpha;
		SkelMesh->SetRelativeLocation(SinkLoc);
		if (AshAlpha >= 1.0f)
		{
			SkelMesh->SetHiddenInGame(true, true);
			if (BossWeaponMeshComp)
			{
				BossWeaponMeshComp->SetHiddenInGame(true, true);
			}
			bBossDeathSequenceActive = false;
		}
	}
}

void AAshboundBossCharacter::ResetCombatActor_Implementation()
{
	if (bWorldGuardianDefeated) { return; }
	ClearFallbackBossTraceTimers();
	bBossDeathSequenceActive = false;
	bBossDeathAnimPaused = false;
	bBossDeathSettleBurstDone = false;
	BossDeathElapsed = 0.0f;
	bPhase2AtmosphereActive = false;
	bPhase2VisualsActive = false;
	Phase2AtmosphereBlend = 0.0f;
	AwakenLightTimer = 0.0f;
	SetArmorMorphStage(BaseStage2Morph, BaseStage3Morph);
	ApplyRimOverlay(0.14f);
	UpdateAuraLightVisual();
	if (bCapturedArenaAtmosphere)
	{
		ApplyArenaAtmosphereBlend(0.0f);
	}
	if (Phase2AuraComp)
	{
		Phase2AuraComp->Deactivate();
	}

	if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		SkelMesh->bPauseAnims = false;
		SkelMesh->SetHiddenInGame(false, true);
		if (bCapturedInitialMeshTransform)
		{
			SkelMesh->SetRelativeLocation(InitialMeshRelLocation);
			SkelMesh->SetRelativeRotation(InitialMeshRelRotation);
		}
	}
	if (BossWeaponMeshComp && BossWeaponMeshComp->GetStaticMesh())
	{
		BossWeaponMeshComp->SetHiddenInGame(false, true);
		BossWeaponMeshComp->SetVisibility(true, true);
	}

	Super::ResetCombatActor_Implementation();
	if (!FMath::IsNearlyZero(CapsuleSpawnDeltaZ))
	{
		AddActorWorldOffset(FVector(0.0f, 0.0f, CapsuleSpawnDeltaZ), false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (CombatAIComp && ConfiguredDecisionIntervalSec > 0.0f && CombatAIComp->GetCombatStyle() != ECombatAIStyle::Auto)
	{
		CombatAIComp->DecisionIntervalSec = ConfiguredDecisionIntervalSec;
	}
	OnBossPhaseChanged.Broadcast(1);
}

void AAshboundBossCharacter::SetArmorMorphStage(float Stage2Weight, float Stage3Weight)
{
	if (ActiveRigType != EAshboundBossRigType::Sevarog)
	{
		return;
	}
	USkeletalMeshComponent* SkelMesh = GetMesh();
	USkeletalMesh* MeshAsset = SkelMesh ? SkelMesh->GetSkeletalMeshAsset() : nullptr;
	if (!SkelMesh || !MeshAsset)
	{
		return;
	}
	auto TrySetMorph = [SkelMesh, MeshAsset](FName MorphName, float Weight)
	{
		if (MeshAsset->FindMorphTarget(MorphName) != nullptr)
		{
			SkelMesh->SetMorphTarget(MorphName, FMath::Clamp(Weight, 0.0f, 1.0f));
		}
	};
	TrySetMorph(TEXT("geo_stage_2_Morph"), Stage2Weight);
	TrySetMorph(TEXT("geo_stage_2_spine_Morph"), Stage2Weight);
	TrySetMorph(TEXT("geo_stage_3_Morph"), Stage3Weight);
}

void AAshboundBossCharacter::HandleDeathblowNodesChanged(int32 RemainingNodes, int32 MaxNodes)
{
	if (MaxNodes >= 2 && RemainingNodes <= 1 && CombatAIComp && CombatAIComp->GetCurrentPhase() < 2)
	{
		CombatAIComp->SetPhase(2);
		CombatAIComp->DecisionIntervalSec = (CombatAIComp->GetCombatStyle() == ECombatAIStyle::Auto)
			? 0.26f
			: FMath::Max(0.18f, CombatAIComp->DecisionIntervalSec * 0.76f);
		CombatAIComp->QueuePhase2TransitionOpener();
		bPhase2VisualsActive = true;
		if (bUseArenaStoryEffects) { CaptureArenaAtmosphere(); bPhase2AtmosphereActive = true; }
		SetArmorMorphStage(Phase2Stage2Morph, Phase2Stage3Morph);
		ApplyRimOverlay(0.30f);
		EnsureGuardianAuraLight();
		UpdateAuraLightVisual();
		// Phase 2 dramatic visual & audio escalation: Niagara aura on real visible mesh + rim flare + burst + roar!
		if (CombatStateComp && CombatStateComp->FeedbackData && GetMesh())
		{
			if (CombatStateComp->FeedbackData->BossPhase2AuraVFX && !Phase2AuraComp)
			{
				const FName AttachSocket = (GetMesh()->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE) ? FName(TEXT("pelvis")) : NAME_None;
				Phase2AuraComp = UNiagaraFunctionLibrary::SpawnSystemAttached(
					CombatStateComp->FeedbackData->BossPhase2AuraVFX,
					GetMesh(),
					AttachSocket,
					FVector::ZeroVector,
					FRotator::ZeroRotator,
					EAttachLocation::SnapToTarget,
					/*bAutoDestroy=*/false);
			}
			if (Phase2AuraComp)
			{
				Phase2AuraComp->SetRelativeScale3D(FVector(0.85f * FMath::Clamp(ActiveMeshScale / 1.08f, 0.95f, 1.35f)));
				Phase2AuraComp->SetVariableLinearColor(TEXT("User.Color"), Phase2AuraColor);
				Phase2AuraComp->Activate(true);
			}
			if (GetWorld())
			{
				if (CombatStateComp->FeedbackData->AshEmbersVFX)
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), CombatStateComp->FeedbackData->AshEmbersVFX, GetActorLocation() + FVector(0.0f, 0.0f, 40.0f), FRotator::ZeroRotator, FVector(1.1f));
				}
				USoundBase* PhaseRoar = CombatStateComp->FeedbackData->BossRoarSFX
					? CombatStateComp->FeedbackData->BossRoarSFX.Get()
					: CombatStateComp->FeedbackData->BossDeathSFX.Get();
				if (PhaseRoar)
				{
					UGameplayStatics::PlaySoundAtLocation(
						GetWorld(),
						PhaseRoar,
						GetActorLocation(),
						0.42f * CombatStateComp->SFXVolumeScale,
						CombatStateComp->FeedbackData->BossRoarSFX ? 0.96f : 1.00f,
						0.0f,
						CombatStateComp->FeedbackData->CombatAttenuation.Get());
				}
				if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
				{
					TSubclassOf<UCameraShakeBase> Shake = CombatStateComp->FeedbackData->HammerSlamCameraShake
						? CombatStateComp->FeedbackData->HammerSlamCameraShake
						: TSubclassOf<UCameraShakeBase>(UAshboundHammerSlamCameraShake::StaticClass());
					const AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(PC);
					PC->ClientStartCameraShake(Shake, 1.65f * (AshPC ? AshPC->GetCameraShakeScale() : 1.0f));
				}
			}
		}
		if (bUseArenaStoryEffects && GetWorld())
		{
			if (AAshboundPlayerController* APC = Cast<AAshboundPlayerController>(GetWorld()->GetFirstPlayerController()))
			{
				APC->PlayFloatingVoiceBeat(TEXT("DLG_P2_Sev_DoNotDie"), BossDisplayName, FText::FromString(TEXT("I do not die.")), true);
			}
		}
		OnBossPhaseChanged.Broadcast(2);
	}
}
