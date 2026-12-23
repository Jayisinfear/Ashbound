#include "Combat/CombatStateComponent.h"
#include "Combat/PostureComponent.h"
#include "Combat/InputBufferComponent.h"
#include "Combat/WeaponTraceComponent.h"
#include "Combat/CombatFeedbackDataAsset.h"
#include "Combat/CombatDebugSubsystem.h"
#include "Combat/AshboundCameraShake.h"
#include "Combat/AshboundGameplayTags.h"
#include "Combat/AshboundCombatInterfaces.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "MotionWarpingComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "AshboundCharacter.h"
#include "AshboundPlayerController.h"
#include "AI/AshboundBossCharacter.h"
#include "AI/CombatAIComponent.h"
#include "Ashbound.h"

UCombatStateComponent::UCombatStateComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCombatStateComponent::BeginPlay()
{
	Super::BeginPlay();

	OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (OwnerCharacter)
	{
		PostureComp = OwnerCharacter->FindComponentByClass<UPostureComponent>();
		InputBufferComp = OwnerCharacter->FindComponentByClass<UInputBufferComponent>();
		WeaponTraceComp = OwnerCharacter->FindComponentByClass<UWeaponTraceComponent>();
	}

	if (!AttackDataTable)
	{
		AttackDataTable = AshboundData::LoadCsvTable(this, FAttackFrameDataRow::StaticStruct(), TEXT("DT_AttackData.csv"));
	}

	if (!AttackDataTable)
	{
		const FString Msg = FString::Printf(TEXT("[Ashbound] %s: AttackDataTable failed to load Data/DT_AttackData.csv!"), *GetNameSafe(GetOwner()));
		UE_LOG(LogAshbound, Error, TEXT("%s"), *Msg);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 8.0f, FColor::Red, Msg);
		}
	}

	if (PostureComp)
	{
		PostureComp->OnPostureBroken.AddDynamic(this, &UCombatStateComponent::HandlePostureBroken);
		PostureComp->OnActorDied.AddDynamic(this, &UCombatStateComponent::HandleActorDied);
	}
}

void UCombatStateComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RestoreDodgeFriction();
	RestoreHitstop();
	ClearFallbackTraceTimers();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PerilousClearHandle);
		World->GetTimerManager().ClearTimer(HitStunClearHandle);
		World->GetTimerManager().ClearTimer(ParryGlintCueHandle);
		World->GetTimerManager().ClearTimer(ResurrectInvulnHandle);
		World->GetTimerManager().ClearTimer(DelayedFeintStartHandle);
		World->GetTimerManager().ClearTimer(DelayedFeintEndHandle);
		World->GetTimerManager().ClearTimer(HammerShockHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void UCombatStateComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Real-time Hitstop recovery (immune to CustomTimeDilation freeze)
	if (bHitstopActive && FPlatformTime::Seconds() >= HitstopEndWallTime)
	{
		RestoreHitstop();
	}

	// Trigger cinematic Deathblow impact, VFX, SFX & victim collapse right at blade contact (~0.52s real-time)
	if (HasTag(AshboundTags::Action_Deathblow) && !bDeathblowImpactTriggered && PendingDeathblowVictim.IsValid())
	{
		if ((FPlatformTime::Seconds() - DeathblowStartWallTime) >= 0.52)
		{
			ExecutePendingDeathblowCollapse();
		}
	}

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	if (HasTag(AshboundTags::Status_PostureBroken) && Now >= PostureBreakEndWorldTime)
	{
		RemoveStatusTag(AshboundTags::Status_PostureBroken);
		if (PostureComp)
		{
			PostureComp->ClearPostureBreak();
		}
	}

	// Complete timed fallback actions if no montage is driving recovery
	if (ActionEndWorldTime > 0.0 && Now >= ActionEndWorldTime)
	{
		FinishActiveAction(TimedActionGeneration);
	}
}

void UCombatStateComponent::SetActionDeadline(double EndWorldTime)
{
	ActionEndWorldTime = EndWorldTime;
	TimedActionGeneration = (EndWorldTime > 0.0) ? ActionGeneration : 0;
}

void UCombatStateComponent::StopAllOwnerMontages(float BlendOut)
{
	if (OwnerCharacter && OwnerCharacter->GetMesh())
	{
		if (UAnimInstance* AnimInst = OwnerCharacter->GetMesh()->GetAnimInstance())
		{
			AnimInst->StopAllMontages(BlendOut);
		}
	}
}

void UCombatStateComponent::PrepareActionTransition(bool bStopMontages)
{
	StopGuard();
	RestoreDodgeFriction();
	ClearFallbackTraceTimers();
	++ActionGeneration;
	SetActionDeadline(0.0);
	ClearActionTags();
	PendingDeathblowVictim.Reset();
	ActiveDeathblowVictim.Reset();
	DeathblowStartWallTime = 0.0;
	bDeathblowImpactTriggered = false;
	bDeathblowIsBackstab = false;
	ActiveAttackMontage.Reset();
	ActiveAttackId = NAME_None;
	bAttackCommitted = false;
	bComboWindowOpen = false;
	bDodgingTowardTarget = false;
	bMikiriWindowActive = false;
	RemoveStatusTag(AshboundTags::Status_IFrames);
	RemoveStatusTag(AshboundTags::Status_Invulnerable);
	if (WeaponTraceComp && WeaponTraceComp->IsSwingActive())
	{
		WeaponTraceComp->EndSwingTrace();
	}
	if (bStopMontages)
	{
		StopAllOwnerMontages(0.10f);
	}
}

void UCombatStateComponent::RestoreDodgeFriction()
{
	if (!bDodgeFrictionApplied || !OwnerCharacter)
	{
		return;
	}
	if (UCharacterMovementComponent* MoveComp = OwnerCharacter->GetCharacterMovement())
	{
		MoveComp->GroundFriction = PreDodgeGroundFriction;
		MoveComp->BrakingDecelerationWalking = PreDodgeBrakingDecel;
		bDodgeFrictionApplied = false;
	}
}

void UCombatStateComponent::RestoreHitstop()
{
	if (AActor* Owner = GetOwner(); Owner && bHitstopActive && FMath::IsNearlyEqual(Owner->CustomTimeDilation, 0.03f))
	{
		Owner->CustomTimeDilation = PreHitstopTimeDilation;
	}
	bHitstopActive = false;
	HitstopEndWallTime = 0.0;
	PreHitstopTimeDilation = 1.0f;
}

void UCombatStateComponent::FinishActiveAction(uint64 ExpectedGenToken)
{
	if (ExpectedGenToken != ActionGeneration)
	{
		return;
	}
	const bool bWasHealing = HasTag(AshboundTags::Action_Healing);
	const bool bWasDeathblow = HasTag(AshboundTags::Action_Deathblow);
	const bool bWasDodging = HasTag(AshboundTags::Action_Dodging);
	const bool bWasPlayerLightCombo = OwnerCharacter && OwnerCharacter->IsPlayerControlled() && ActiveAttackId.ToString().StartsWith(TEXT("Player_Light_"));
	if (bWasPlayerLightCombo && GetWorld())
	{
		LastLightAttackEndWorldTime = GetWorld()->GetTimeSeconds();
	}
	else if (HasTag(AshboundTags::Action_Attacking))
	{
		LastLightAttackEndWorldTime = 0.0;
	}
	SetActionDeadline(0.0);
	ClearFallbackTraceTimers();
	RestoreDodgeFriction();
	if (bWasDodging)
	{
		// Cleanly blend out lingering dash clips so the character never glides around in a mid-dash pose.
		StopAllOwnerMontages(0.14f);
	}

	if (bWasHealing && !bHealAppliedThisDrink && PostureComp)
	{
		bHealAppliedThisDrink = true;
		PostureComp->ApplyHealAmount(PostureComp->HealPerGourd);
		if (!bConsumeGourdOnStart)
		{
			PostureComp->TryConsumeGourdCharge();
		}
	}
	if (bWasDeathblow && !bDeathblowImpactTriggered && PendingDeathblowVictim.IsValid())
	{
		ExecutePendingDeathblowCollapse();
	}

	ClearActionTags();
	ActiveDeathblowVictim.Reset();
	DeathblowStartWallTime = 0.0;
	bDeathblowImpactTriggered = false;
	bDeathblowIsBackstab = false;
	bDodgingTowardTarget = false;
	bMikiriWindowActive = false;
	bComboWindowOpen = false;
	RemoveStatusTag(AshboundTags::Status_IFrames);
	RemoveStatusTag(AshboundTags::Status_Invulnerable);
	if (WeaponTraceComp && WeaponTraceComp->IsSwingActive())
	{
		WeaponTraceComp->EndSwingTrace();
	}

	HandleBufferedInputIfReady();
}

void UCombatStateComponent::ClearFallbackTraceTimers()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FallbackTraceStartHandle);
		World->GetTimerManager().ClearTimer(FallbackTraceEndHandle);
		World->GetTimerManager().ClearTimer(DodgeIFramesEndHandle);
		World->GetTimerManager().ClearTimer(ParryGlintCueHandle);
		World->GetTimerManager().ClearTimer(DelayedFeintStartHandle);
		World->GetTimerManager().ClearTimer(DelayedFeintEndHandle);
	}
	FeintMontage.Reset();
}

bool UCombatStateComponent::IsPlayerFactionActor(const AActor* Actor)
{
	if (!Actor)
	{
		return false;
	}
	if (Actor->IsA<AAshboundCharacter>())
	{
		return true;
	}
	if (const APawn* P = Cast<APawn>(Actor))
	{
		return P->IsPlayerControlled();
	}
	return false;
}

bool UCombatStateComponent::AreActorsHostile(const AActor* A, const AActor* B)
{
	if (!A || !B || A == B)
	{
		return false;
	}
	return IsPlayerFactionActor(A) != IsPlayerFactionActor(B);
}

void UCombatStateComponent::HandleWallClank(const FVector& ClankLocation, const FVector& ClankNormal)
{
	if (!GetWorld() || HasTag(AshboundTags::Status_Dead))
	{
		return;
	}
	const FAttackFrameDataRow* Row = FindAttackRow(ActiveAttackId);
	const bool bSuperArmor = Row && Row->bAttackerHasSuperArmor;

	if (FeedbackData)
	{
		UNiagaraSystem* ClankFX = FeedbackData->WallClankSparkVFX ? FeedbackData->WallClankSparkVFX.Get() : FeedbackData->BlockSparkVFX.Get();
		if (ClankFX)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ClankFX, ClankLocation, ClankNormal.Rotation());
		}
		USoundBase* ClankSFX = FeedbackData->WallClankSFX ? FeedbackData->WallClankSFX.Get() : FeedbackData->DeflectClangSFX.Get();
		if (ClankSFX)
		{
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), ClankSFX, ClankLocation, 0.88f * SFXVolumeScale, FMath::FRandRange(0.95f, 1.05f), 0.0f, FeedbackData->CombatAttenuation.Get());
		}
		TSubclassOf<UCameraShakeBase> Shake = FeedbackData->WallClankCameraShake
			? FeedbackData->WallClankCameraShake
			: TSubclassOf<UCameraShakeBase>(UAshboundWallClankCameraShake::StaticClass());
		if (OwnerCharacter)
		{
			if (APlayerController* PC = Cast<APlayerController>(OwnerCharacter->GetController()))
			{
				const AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(PC);
				PC->ClientStartCameraShake(Shake, AshPC ? AshPC->GetCameraShakeScale() : 1.0f);
			}
		}
	}
	TriggerActorHitstop(nullptr, 0.045f);
	if (!bSuperArmor)
	{
		InterruptCurrentAction();
		if (OwnerCharacter && FeedbackData && FeedbackData->DeflectRecoilMontage)
		{
			if (UAnimInstance* AnimInst = OwnerCharacter->GetMesh() ? OwnerCharacter->GetMesh()->GetAnimInstance() : nullptr)
			{
				AnimInst->Montage_Play(FeedbackData->DeflectRecoilMontage, 1.15f);
			}
		}
	}
}

void UCombatStateComponent::TriggerDelayedFeintHold(float DelayBeforeHoldSec, float HoldDurationSec)
{
	UWorld* World = GetWorld();
	if (!World || !HasTag(AshboundTags::Action_Attacking) || !ActiveAttackMontage.IsValid())
	{
		return;
	}
	const uint64 GenToken = ActionGeneration;
	const float SafeHold = FMath::Clamp(HoldDurationSec, 0.18f, 0.65f);
	const float SafeDelay = FMath::Clamp(DelayBeforeHoldSec, 0.06f, 0.35f);
	TWeakObjectPtr<UCombatStateComponent> WeakSelf(this);

	World->GetTimerManager().ClearTimer(DelayedFeintStartHandle);
	World->GetTimerManager().ClearTimer(DelayedFeintEndHandle);
	World->GetTimerManager().SetTimer(DelayedFeintStartHandle, [WeakSelf, GenToken, SafeHold]()
	{
		if (!WeakSelf.IsValid() || WeakSelf->ActionGeneration != GenToken || !WeakSelf->HasTag(AshboundTags::Action_Attacking))
		{
			return;
		}
		ACharacter* Char = WeakSelf->OwnerCharacter.Get();
		UAnimMontage* M = WeakSelf->ActiveAttackMontage.Get();
		UAnimInstance* AI = (Char && Char->GetMesh()) ? Char->GetMesh()->GetAnimInstance() : nullptr;
		if (!AI || !M || !AI->Montage_IsPlaying(M))
		{
			return;
		}
		WeakSelf->SavedPreFeintPlayRate = FMath::Max(0.2f, AI->Montage_GetPlayRate(M));
		WeakSelf->FeintMontage = M;
		// Slow the windup dramatically to create an iconic Elden Ring delayed feint!
		AI->Montage_SetPlayRate(M, 0.14f);
		if (WeakSelf->GetWorld())
		{
			if (WeakSelf->ActionEndWorldTime > 0.0)
			{
				WeakSelf->SetActionDeadline(WeakSelf->ActionEndWorldTime + static_cast<double>(SafeHold));
			}
			if (const UCombatFeedbackDataAsset* FB = WeakSelf->FeedbackData.Get())
			{
				if (FB->BossFeintGlintSFX)
				{
					UGameplayStatics::PlaySoundAtLocation(WeakSelf->GetWorld(), FB->BossFeintGlintSFX, Char->GetActorLocation(), 0.70f * WeakSelf->SFXVolumeScale, FMath::FRandRange(0.96f, 1.04f), 0.0f, FB->CombatAttenuation.Get());
				}
				UNiagaraSystem* Glint = FB->ParryGlintVFX ? FB->ParryGlintVFX.Get() : FB->DeflectSparkVFX.Get();
				if (Glint)
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(WeakSelf->GetWorld(), Glint, Char->GetActorLocation() + Char->GetActorForwardVector() * 55.0f + FVector(0.0f, 0.0f, 70.0f));
				}
			}
			WeakSelf->GetWorld()->GetTimerManager().SetTimer(WeakSelf->DelayedFeintEndHandle, [WeakSelf, GenToken]()
			{
				if (!WeakSelf.IsValid() || WeakSelf->ActionGeneration != GenToken || !WeakSelf->HasTag(AshboundTags::Action_Attacking))
				{
					return;
				}
				ACharacter* C = WeakSelf->OwnerCharacter.Get();
				UAnimMontage* FM = WeakSelf->FeintMontage.Get();
				UAnimInstance* AInst = (C && C->GetMesh()) ? C->GetMesh()->GetAnimInstance() : nullptr;
				if (AInst && FM && AInst->Montage_IsPlaying(FM))
				{
					AInst->Montage_SetPlayRate(FM, WeakSelf->SavedPreFeintPlayRate * 1.18f);
				}
			}, SafeHold, false);
		}
	}, SafeDelay, false);
}

void UCombatStateComponent::InterruptCurrentAction()
{
	ClearFallbackTraceTimers();
	RestoreDodgeFriction();
	StopAllOwnerMontages(0.08f);
	++ActionGeneration;
	SetActionDeadline(0.0);

	ClearActionTags();
	PendingDeathblowVictim.Reset();
	ActiveDeathblowVictim.Reset();
	DeathblowStartWallTime = 0.0;
	bDeathblowImpactTriggered = false;
	bDeathblowIsBackstab = false;
	ActiveAttackMontage.Reset();
	ComboIndex = 0;
	LastLightAttackEndWorldTime = 0.0;
	ActiveAttackId = NAME_None;
	bAttackCommitted = false;
	bComboWindowOpen = false;
	bDodgingTowardTarget = false;
	bMikiriWindowActive = false;
	bHealAppliedThisDrink = true;

	RemoveStatusTag(AshboundTags::Status_IFrames);
	RemoveStatusTag(AshboundTags::Status_Invulnerable);

	if (WeaponTraceComp && WeaponTraceComp->IsSwingActive())
	{
		WeaponTraceComp->EndSwingTrace();
	}
}

void UCombatStateComponent::OnAttackMontageEnded(UAnimMontage* Montage, bool bInterrupted, uint64 GenToken)
{
	if (ActionGeneration == GenToken && HasTag(AshboundTags::Action_Attacking))
	{
		if (bInterrupted)
		{
			InterruptCurrentAction();
		}
		else
		{
			FinishActiveAction(GenToken);
		}
	}
}

void UCombatStateComponent::AddStatusTag(FGameplayTag Tag)
{
	if (Tag.IsValid())
	{
		ActiveTags.AddTag(Tag);
	}
}

void UCombatStateComponent::RemoveStatusTag(FGameplayTag Tag)
{
	if (Tag.IsValid())
	{
		ActiveTags.RemoveTag(Tag);
	}
}

void UCombatStateComponent::ClearActionTags()
{
	ActiveTags.RemoveTag(AshboundTags::Action_Attacking);
	ActiveTags.RemoveTag(AshboundTags::Action_Dodging);
	ActiveTags.RemoveTag(AshboundTags::Action_Healing);
	ActiveTags.RemoveTag(AshboundTags::Action_Deathblow);
	ActiveTags.RemoveTag(AshboundTags::Action_Mikiri);
	ActiveTags.RemoveTag(AshboundTags::Action_JumpKick);
	ActiveTags.RemoveTag(AshboundTags::Action_Prosthetic);
	ActiveTags.RemoveTag(AshboundTags::Action_Grappling);
}

bool UCombatStateComponent::CanStartAction() const
{
	if (HasTag(AshboundTags::Status_Dead) || HasTag(AshboundTags::Status_PostureBroken) || HasTag(AshboundTags::Status_HitStun))
	{
		return false;
	}
	if (HasTag(AshboundTags::Action_Deathblow) || HasTag(AshboundTags::Action_Grappling))
	{
		return false;
	}
	return true;
}

void UCombatStateComponent::SetComboWindowOpen(bool bOpen, const UAnimSequenceBase* SourceAnim)
{
	// Ignore NotifyEnd from an interrupted prior combo montage so mashing LMB never closes the new swing's window!
	if (SourceAnim && ActiveAttackMontage.IsValid() && SourceAnim != ActiveAttackMontage.Get())
	{
		return;
	}
	bComboWindowOpen = bOpen;
	if (bOpen)
	{
		HandleBufferedInputIfReady();
	}
}

void UCombatStateComponent::HandleBufferedInputIfReady()
{
	if (!InputBufferComp)
	{
		return;
	}

	const EBufferedCombatInput Pending = InputBufferComp->PeekValidInput();
	if (Pending == EBufferedCombatInput::None)
	{
		return;
	}

	bool bConsumed = false;
	switch (Pending)
	{
	case EBufferedCombatInput::LightAttack:
		bConsumed = TryStartLightAttack();
		break;
	case EBufferedCombatInput::ChargedThrust:
		bConsumed = TryStartHeavyAttack(/*bCharged=*/bEnableSekiroDeflect);
		break;
	case EBufferedCombatInput::Guard:
		bConsumed = TryStartGuard();
		break;
	case EBufferedCombatInput::Heal:
		bConsumed = TryStartHeal();
		break;
	default:
		break;
	}

	if (bConsumed)
	{
		InputBufferComp->ConsumeBufferedInput();
	}
}

const FAttackFrameDataRow* UCombatStateComponent::FindAttackRow(FName AttackId) const
{
	if (!AttackDataTable || AttackId.IsNone())
	{
		return nullptr;
	}
	return AttackDataTable->FindRow<FAttackFrameDataRow>(AttackId, TEXT("AshboundFindAttackRow"), false);
}

void UCombatStateComponent::SetEquippedWeapon(EPlayerWeaponType NewWeapon)
{
	EquippedWeapon = NewWeapon;
	switch (NewWeapon)
	{
	case EPlayerWeaponType::WarHammer:
		WeaponDamageMultiplier = 1.20f;
		WeaponPostureMultiplier = 1.45f;
		WeaponSpeedMultiplier = 0.86f;
		WeaponStaminaMultiplier = 1.38f;
		break;
	case EPlayerWeaponType::BattleAxe:
		WeaponDamageMultiplier = 1.05f;
		WeaponPostureMultiplier = 1.15f;
		WeaponSpeedMultiplier = 0.90f;
		WeaponStaminaMultiplier = 1.20f;
		break;
	default:
		WeaponDamageMultiplier = 0.85f;
		WeaponPostureMultiplier = 0.90f;
		WeaponSpeedMultiplier = 1.0f;
		WeaponStaminaMultiplier = 1.0f;
		break;
	}
}

void UCombatStateComponent::SetArmorMultipliers(float InDamageTakenMult, float InPostureTakenMult, float InRollSpeedMult)
{
	ArmorDamageTakenMultiplier = FMath::Clamp(InDamageTakenMult, 0.25f, 2.0f);
	ArmorPostureTakenMultiplier = FMath::Clamp(InPostureTakenMult, 0.25f, 2.0f);
	ArmorRollSpeedMultiplier = FMath::Clamp(InRollSpeedMult, 0.65f, 1.35f);
}

bool UCombatStateComponent::TryStartLightAttack()
{
	static const FName ComboIds[] = {
		TEXT("Player_Light_1"),
		TEXT("Player_Light_2"),
		TEXT("Player_Light_3"),
		TEXT("Player_Light_4")
	};

	if (HasTag(AshboundTags::Action_Attacking) && !bComboWindowOpen)
	{
		if (InputBufferComp)
		{
			InputBufferComp->BufferInput(EBufferedCombatInput::LightAttack);
		}
		return false;
	}

	if (!CanStartAction())
	{
		return false;
	}

	const bool bIsPlayerPawn = OwnerCharacter && OwnerCharacter->IsPlayerControlled();
	if (bIsPlayerPawn && PostureComp && !PostureComp->HasStamina())
	{
		return false;
	}
	const bool bWithinComboGrace = GetWorld() && LastLightAttackEndWorldTime > 0.0 && (GetWorld()->GetTimeSeconds() - LastLightAttackEndWorldTime) <= 1.25;
	const bool bAdvanceCombo = (HasTag(AshboundTags::Action_Attacking) && bComboWindowOpen) || (!HasTag(AshboundTags::Action_Attacking) && bWithinComboGrace);
	const int32 CandidateComboIndex = bAdvanceCombo ? ((ComboIndex + 1) % 4) : 0;
	if (TryStartAttackById(ComboIds[CandidateComboIndex]))
	{
		if (bIsPlayerPawn && PostureComp)
		{
			PostureComp->TryConsumeStamina(14.0f * WeaponStaminaMultiplier);
		}
		ComboIndex = CandidateComboIndex;
		LastLightAttackEndWorldTime = 0.0;
		return true;
	}
	return false;
}

bool UCombatStateComponent::TryStartHeavyAttack(bool bCharged)
{
	if (!CanStartAction() || HasTag(AshboundTags::Action_Healing) || HasTag(AshboundTags::Action_Dodging))
	{
		return false;
	}
	if (HasTag(AshboundTags::Action_Attacking) && !bComboWindowOpen)
	{
		if (InputBufferComp)
		{
			InputBufferComp->BufferInput(EBufferedCombatInput::ChargedThrust);
		}
		return false;
	}
	const bool bIsPlayerPawn = OwnerCharacter && OwnerCharacter->IsPlayerControlled();
	if (bIsPlayerPawn && PostureComp && !PostureComp->HasStamina())
	{
		return false;
	}
	const FName PrimaryHeavyId = bCharged ? FName(TEXT("Player_ChargeAttack")) : FName(TEXT("Player_HeavyAttack"));
	const FName ChosenId = FindAttackRow(PrimaryHeavyId) ? PrimaryHeavyId : FName(TEXT("Player_ChargedThrust"));
	const float StaminaCost = (bCharged ? 34.0f : 26.0f) * WeaponStaminaMultiplier;
	if (TryStartAttackById(ChosenId))
	{
		if (bIsPlayerPawn && PostureComp)
		{
			PostureComp->TryConsumeStamina(StaminaCost);
		}
		ComboIndex = 0;
		LastLightAttackEndWorldTime = 0.0;
		return true;
	}
	return false;
}

bool UCombatStateComponent::TryStartChargedThrust()
{
	if (HasTag(AshboundTags::Action_Attacking) && !bComboWindowOpen)
	{
		if (InputBufferComp)
		{
			InputBufferComp->BufferInput(EBufferedCombatInput::ChargedThrust);
		}
		return false;
	}
	if (HasTag(AshboundTags::Action_Guarding) || HasTag(AshboundTags::Action_Dodging) || HasTag(AshboundTags::Action_Healing))
	{
		return false;
	}
	const bool bIsPlayerPawn = OwnerCharacter && OwnerCharacter->IsPlayerControlled();
	if (bIsPlayerPawn && PostureComp && !PostureComp->HasStamina())
	{
		return false;
	}
	if (TryStartAttackById(TEXT("Player_ChargedThrust")))
	{
		if (bIsPlayerPawn && PostureComp)
		{
			PostureComp->TryConsumeStamina(22.0f * WeaponStaminaMultiplier);
		}
		return true;
	}
	return false;
}

bool UCombatStateComponent::TryStartCombatArt()
{
	const bool bIsPlayerPawn = OwnerCharacter && OwnerCharacter->IsPlayerControlled();
	if (bIsPlayerPawn && PostureComp && !PostureComp->HasStamina())
	{
		return false;
	}
	if (TryStartAttackById(TEXT("Player_CombatArt_Whirlwind")))
	{
		if (bIsPlayerPawn && PostureComp)
		{
			PostureComp->TryConsumeStamina(24.0f * WeaponStaminaMultiplier);
		}
		return true;
	}
	return false;
}

void UCombatStateComponent::ApplyBriefHitStun(float DurationSec)
{
	UWorld* World = GetWorld();
	if (!World || HasTag(AshboundTags::Status_Dead) || DurationSec <= 0.0f)
	{
		return;
	}

	InterruptCurrentAction();
	StopGuard();
	AddStatusTag(AshboundTags::Status_HitStun);

	if (OwnerCharacter && FeedbackData && FeedbackData->HitReactMontage)
	{
		if (UAnimInstance* AnimInst = OwnerCharacter->GetMesh() ? OwnerCharacter->GetMesh()->GetAnimInstance() : nullptr)
		{
			AnimInst->Montage_Play(FeedbackData->HitReactMontage, 1.0f);
		}
	}

	World->GetTimerManager().ClearTimer(HitStunClearHandle);
	const uint64 Token = ++HitStunGeneration;
	TWeakObjectPtr<UCombatStateComponent> WeakSelf(this);
	World->GetTimerManager().SetTimer(HitStunClearHandle, [WeakSelf, Token]()
	{
		if (WeakSelf.IsValid() && WeakSelf->HitStunGeneration == Token)
		{
			WeakSelf->RemoveStatusTag(AshboundTags::Status_HitStun);
		}
	}, FMath::Clamp(DurationSec, 0.2f, 3.0f), false);
}

bool UCombatStateComponent::TryStartAttackById(FName AttackId)
{
	if (!CanStartAction() || HasTag(AshboundTags::Action_Healing))
	{
		return false;
	}
	if (HasTag(AshboundTags::Action_Attacking) && !bComboWindowOpen)
	{
		return false;
	}

	const FAttackFrameDataRow* Row = FindAttackRow(AttackId);
	if (!Row)
	{
		return false;
	}

	const bool bIsPlayerSprintSlash = OwnerCharacter && OwnerCharacter->IsPlayerControlled() && AttackId == TEXT("Player_SprintSlash");
	if (bIsPlayerSprintSlash && PostureComp && !PostureComp->HasStamina())
	{
		return false;
	}

	const bool bChainingAttack = HasTag(AshboundTags::Action_Attacking) && bComboWindowOpen;
	// Let Montage_Play cross-fade directly between consecutive combo swings instead of snapping through idle.
	PrepareActionTransition(!bChainingAttack);
	ActiveTags.AddTag(AshboundTags::Action_Attacking);
	ActiveAttackId = AttackId;

	float EffectivePlayRate = Row->PlayRate;
	if (!PlayAttackMontageOrFallback(*Row, EffectivePlayRate))
	{
		ClearActionTags();
		ActiveAttackId = NAME_None;
		ComboIndex = 0;
		bAttackCommitted = false;
		bComboWindowOpen = false;
		SetActionDeadline(0.0);
		return false;
	}
	if (bIsPlayerSprintSlash && PostureComp)
	{
		PostureComp->TryConsumeStamina(18.0f * WeaponStaminaMultiplier);
	}
	// Weapon-specific startup & lunge timings so War Hammer / Battle Axe never borrow Sword telegraph windows!
	float BaseStartupSec = Row->StartupSec;
	float BaseLungeDist = Row->LungeDistance;
	if (OwnerCharacter && OwnerCharacter->IsPlayerControlled())
	{
		if (EquippedWeapon == EPlayerWeaponType::WarHammer)
		{
			BaseStartupSec = (Row->AttackId == TEXT("Player_ChargeAttack")) ? 0.72f
				: (Row->AttackId == TEXT("Player_HeavyAttack") ? 0.48f : 0.36f);
			BaseLungeDist = Row->LungeDistance * 1.14f;
		}
		else if (EquippedWeapon == EPlayerWeaponType::BattleAxe)
		{
			BaseStartupSec = (Row->AttackId == TEXT("Player_ChargeAttack")) ? 0.62f
				: (Row->AttackId == TEXT("Player_HeavyAttack") ? 0.42f : 0.32f);
			BaseLungeDist = Row->LungeDistance * 1.08f;
		}
	}
	ApplyAttackLunge(BaseLungeDist);
	const float EffectiveStartupSec = FMath::Max(0.12f, BaseStartupSec / FMath::Max(0.1f, EffectivePlayRate * WeaponSpeedMultiplier));
	if (CurrentTarget.IsValid() && CurrentTarget->GetClass()->ImplementsInterface(UAshboundDangerReceiver::StaticClass()))
	{
		IAshboundDangerReceiver::Execute_NotifyIncomingAttack(CurrentTarget.Get(), GetOwner(), AttackId, Row->PerilousType, EffectiveStartupSec);
		if (Row->PerilousType != EPerilousType::None)
		{
			const FVector Origin = OwnerCharacter ? OwnerCharacter->GetActorLocation() : FVector::ZeroVector;
			IAshboundDangerReceiver::Execute_NotifyDanger(CurrentTarget.Get(), Origin, GetOwner(), Row->PerilousType);
		}
	}

	// Spawn a visible blade glint flash right as the deflect/counter timing window opens (~0.20s before blade contact).
	if (GetWorld() && OwnerCharacter && FeedbackData)
	{
		const uint64 GlintGen = ActionGeneration;
		const EPerilousType AttackPerilous = Row->PerilousType;
		const float GlintDelay = FMath::Max(0.03f, EffectiveStartupSec - 0.20f);
		TWeakObjectPtr<UCombatStateComponent> WeakSelf(this);
		GetWorld()->GetTimerManager().SetTimer(ParryGlintCueHandle, [WeakSelf, GlintGen, AttackPerilous]()
		{
			if (!WeakSelf.IsValid() || WeakSelf->ActionGeneration != GlintGen || !WeakSelf->HasTag(AshboundTags::Action_Attacking))
			{
				return;
			}
			ACharacter* Char = WeakSelf->OwnerCharacter.Get();
			const UCombatFeedbackDataAsset* FB = WeakSelf->FeedbackData.Get();
			if (!Char || !FB || !WeakSelf->GetWorld())
			{
				return;
			}
			UNiagaraSystem* GlintSys = (AttackPerilous != EPerilousType::None)
				? (FB->PerilousGlintVFX ? FB->PerilousGlintVFX.Get() : FB->DeflectSparkVFX.Get())
				: (FB->ParryGlintVFX ? FB->ParryGlintVFX.Get() : FB->DeflectSparkVFX.Get());
			if (!GlintSys)
			{
				return;
			}
			FVector GlintLoc = Char->GetActorLocation() + Char->GetActorForwardVector() * 55.0f + FVector(0.0f, 0.0f, 35.0f);
			if (const USkeletalMeshComponent* MeshComp = Char->GetMesh())
			{
				const FName TipSock = WeakSelf->WeaponTraceComp ? WeakSelf->WeaponTraceComp->TipSocketName : NAME_None;
				const FName BaseSock = WeakSelf->WeaponTraceComp ? WeakSelf->WeaponTraceComp->BaseSocketName : NAME_None;
				if (!TipSock.IsNone() && MeshComp->DoesSocketExist(TipSock))
				{
					GlintLoc = MeshComp->GetSocketLocation(TipSock);
				}
				else if (!BaseSock.IsNone() && MeshComp->DoesSocketExist(BaseSock))
				{
					GlintLoc = MeshComp->GetSocketLocation(BaseSock);
				}
				else if (MeshComp->DoesSocketExist(TEXT("weapon_tip")))
				{
					GlintLoc = MeshComp->GetSocketLocation(TEXT("weapon_tip"));
				}
				else if (MeshComp->DoesSocketExist(TEXT("weapon_base")))
				{
					GlintLoc = MeshComp->GetSocketLocation(TEXT("weapon_base"));
				}
			}
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(WeakSelf->GetWorld(), GlintSys, GlintLoc, Char->GetActorRotation());
		}, GlintDelay, false);
	}
	return true;
}

bool UCombatStateComponent::PlayAttackMontageOrFallback(const FAttackFrameDataRow& Row, float& OutEffectivePlayRate)
{
	OutEffectivePlayRate = Row.PlayRate;
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const double Now = World->GetTimeSeconds();
	UAnimMontage* LoadedMontage = Row.Montage.IsNull() ? nullptr : Row.Montage.LoadSynchronous();
	// Dedicated native Paragon movesets for War Hammer & Executioner's Axe (skip sword sections & match play rates!)
	bool bSwappedWeaponMontage = false;
	float BasePlayRate = Row.PlayRate;
	if (OwnerCharacter && OwnerCharacter->IsPlayerControlled() && FeedbackData)
	{
		if (EquippedWeapon == EPlayerWeaponType::WarHammer)
		{
			if ((Row.AttackId == TEXT("Player_Light_1") || Row.AttackId == TEXT("Player_Light_3")) && FeedbackData->HammerLight1Montage)
			{
				LoadedMontage = FeedbackData->HammerLight1Montage.Get();
				BasePlayRate = 1.05f;
				bSwappedWeaponMontage = true;
			}
			else if ((Row.AttackId == TEXT("Player_Light_2") || Row.AttackId == TEXT("Player_Light_4")) && FeedbackData->HammerLight2Montage)
			{
				LoadedMontage = FeedbackData->HammerLight2Montage.Get();
				BasePlayRate = 1.18f;
				bSwappedWeaponMontage = true;
			}
			else if (Row.AttackId == TEXT("Player_HeavyAttack") && FeedbackData->HammerHeavyMontage)
			{
				LoadedMontage = FeedbackData->HammerHeavyMontage.Get();
				BasePlayRate = 1.22f;
				bSwappedWeaponMontage = true;
			}
			else if (Row.AttackId == TEXT("Player_ChargeAttack") && FeedbackData->HammerChargeMontage)
			{
				LoadedMontage = FeedbackData->HammerChargeMontage.Get();
				BasePlayRate = 1.08f;
				bSwappedWeaponMontage = true;
			}
		}
		else if (EquippedWeapon == EPlayerWeaponType::BattleAxe)
		{
			if ((Row.AttackId == TEXT("Player_Light_1") || Row.AttackId == TEXT("Player_Light_3")) && FeedbackData->AxeLight1Montage)
			{
				LoadedMontage = FeedbackData->AxeLight1Montage.Get();
				BasePlayRate = 1.08f;
				bSwappedWeaponMontage = true;
			}
			else if ((Row.AttackId == TEXT("Player_Light_2") || Row.AttackId == TEXT("Player_Light_4")) && FeedbackData->AxeLight2Montage)
			{
				LoadedMontage = FeedbackData->AxeLight2Montage.Get();
				BasePlayRate = 1.15f;
				bSwappedWeaponMontage = true;
			}
			else if (Row.AttackId == TEXT("Player_HeavyAttack") && FeedbackData->AxeHeavyMontage)
			{
				LoadedMontage = FeedbackData->AxeHeavyMontage.Get();
				BasePlayRate = 1.10f;
				bSwappedWeaponMontage = true;
			}
			else if (Row.AttackId == TEXT("Player_ChargeAttack") && FeedbackData->AxeChargeMontage)
			{
				LoadedMontage = FeedbackData->AxeChargeMontage.Get();
				BasePlayRate = 1.12f;
				bSwappedWeaponMontage = true;
			}
		}
	}
	const float SafePlayRate = FMath::Max(0.1f, BasePlayRate * WeaponSpeedMultiplier);
	OutEffectivePlayRate = SafePlayRate / FMath::Max(0.1f, WeaponSpeedMultiplier);

	if (OwnerCharacter && LoadedMontage)
	{
		if (UAnimInstance* AnimInst = OwnerCharacter->GetMesh() ? OwnerCharacter->GetMesh()->GetAnimInstance() : nullptr)
		{
			// Single source of truth: SafePlayRate drives playback speed.
			ActiveAttackMontage.Reset();
			const float Duration = AnimInst->Montage_Play(LoadedMontage, SafePlayRate);
			if (Duration > 0.0f)
			{
				ActiveAttackMontage = LoadedMontage;
				if (!bSwappedWeaponMontage && !Row.MontageSection.IsNone())
				{
					if (LoadedMontage->IsValidSectionName(Row.MontageSection))
					{
						AnimInst->Montage_JumpToSection(Row.MontageSection, LoadedMontage);
					}
					else
					{
						UE_LOG(LogAshbound, Warning, TEXT("[Ashbound] Attack '%s' specifies unknown montage section '%s' on %s"),
							*Row.AttackId.ToString(), *Row.MontageSection.ToString(), *GetNameSafe(LoadedMontage));
					}
				}
				const uint64 GenToken = ActionGeneration;
				FOnMontageEnded EndDelegate;
				EndDelegate.BindWeakLambda(this, [this, GenToken](UAnimMontage* EndedMontage, bool bInterrupted)
				{
					OnAttackMontageEnded(EndedMontage, bInterrupted, GenToken);
				});
				AnimInst->Montage_SetEndDelegate(EndDelegate, LoadedMontage);
				SetActionDeadline(Now + static_cast<double>(Duration) + 0.12);
				return true;
			}
		}
	}

	// Placeholder fallback when montage is not yet assigned in Editor:
	// Activates trace after scaled startup for a crisp 0.14s swing window so C++ combat & Feel Gauntlet are testable.
	const float FallbackStartupSec = FMath::Max(0.02f, Row.StartupSec / FMath::Max(0.1f, SafePlayRate));
	SetActionDeadline(Now + static_cast<double>(FallbackStartupSec + 0.24f));
	if (WeaponTraceComp)
	{
		const FName SwingId = Row.AttackId;
		const uint64 GenToken = ActionGeneration;
		TWeakObjectPtr<UWeaponTraceComponent> WeakTrace(WeaponTraceComp);
		TWeakObjectPtr<UCombatStateComponent> WeakSelf(this);

		World->GetTimerManager().SetTimer(FallbackTraceStartHandle, [WeakTrace, WeakSelf, SwingId, GenToken]()
		{
			if (WeakSelf.IsValid() && WeakSelf->ActionGeneration == GenToken &&
				WeakSelf->HasTag(AshboundTags::Action_Attacking) && WeakTrace.IsValid())
			{
				WeakSelf->MarkAttackCommitted();
				WeakTrace->BeginSwingTrace(SwingId);
			}
		}, FallbackStartupSec, false);

		World->GetTimerManager().SetTimer(FallbackTraceEndHandle, [WeakTrace, WeakSelf, GenToken]()
		{
			if (WeakSelf.IsValid() && WeakSelf->ActionGeneration == GenToken &&
				WeakTrace.IsValid() && WeakTrace->IsSwingActive())
			{
				WeakTrace->EndSwingTrace();
			}
		}, FMath::Max(0.05f, FallbackStartupSec + 0.14f), false);
	}
	return true;
}

void UCombatStateComponent::ApplyAttackLunge(float Distance)
{
	if (!OwnerCharacter || Distance <= 0.0f)
	{
		return;
	}

	FVector Dir = OwnerCharacter->GetActorForwardVector();
	float LaunchSpeed = FMath::Clamp(Distance * 2.2f, 120.0f, 520.0f);
	if (CurrentTarget.IsValid())
	{
		FVector ToTarget = CurrentTarget->GetActorLocation() - OwnerCharacter->GetActorLocation();
		ToTarget.Z = 0.0f;
		const float Dist2D = ToTarget.Size();
		if (!ToTarget.IsNearlyZero())
		{
			Dir = ToTarget.GetSafeNormal();
			OwnerCharacter->SetActorRotation(Dir.Rotation());
		}
		// Close to crisp blade contact spacing (~95cm) so enemy and player slashes consistently connect.
		const float RemainingGap = FMath::Max(0.0f, Dist2D - 95.0f);
		LaunchSpeed = FMath::Min(LaunchSpeed, RemainingGap * 3.4f);
		if (LaunchSpeed < 20.0f)
		{
			return;
		}
	}

	OwnerCharacter->LaunchCharacter(Dir * LaunchSpeed, true, false);
}

bool UCombatStateComponent::TryStartGuard()
{
	if (!bEnableSekiroDeflect || !CanStartAction())
	{
		return false;
	}

	// Sekiro rule: guard can cancel attack startup/early-recovery frames before commit!
	if (HasTag(AshboundTags::Action_Attacking))
	{
		if (bAttackCommitted && !bComboWindowOpen)
		{
			if (InputBufferComp)
			{
				InputBufferComp->BufferInput(EBufferedCombatInput::Guard);
			}
			return false;
		}
		ClearFallbackTraceTimers();
		++ActionGeneration;
		SetActionDeadline(0.0);
		ClearActionTags();
		ActiveAttackId = NAME_None;
		bAttackCommitted = false;
		bComboWindowOpen = false;
		bDodgingTowardTarget = false;
		bMikiriWindowActive = false;
		RemoveStatusTag(AshboundTags::Status_IFrames);
		if (WeaponTraceComp && WeaponTraceComp->IsSwingActive())
		{
			WeaponTraceComp->EndSwingTrace();
		}
		StopAllOwnerMontages(0.08f);
	}

	if (HasTag(AshboundTags::Action_Healing))
	{
		return false;
	}

	const bool bWasGuarding = HasTag(AshboundTags::Action_Guarding);
	ActiveTags.AddTag(AshboundTags::Action_Guarding);
	if (PostureComp)
	{
		PostureComp->SetGuardingState(true);
	}

	if (!bWasGuarding)
	{
		if (InputBufferComp)
		{
			InputBufferComp->RecordGuardPress();
		}
		else if (GetWorld())
		{
			AIGuardPressedTime = GetWorld()->GetTimeSeconds();
		}
	}
	return true;
}

void UCombatStateComponent::TryResumeHeldGuard()
{
	if (!bEnableSekiroDeflect || !CanStartAction() || HasTag(AshboundTags::Action_Guarding) || HasTag(AshboundTags::Action_Attacking) ||
		HasTag(AshboundTags::Action_Dodging) || HasTag(AshboundTags::Action_Healing))
	{
		return;
	}
	ActiveTags.AddTag(AshboundTags::Action_Guarding);
	if (PostureComp)
	{
		PostureComp->SetGuardingState(true);
	}
}

void UCombatStateComponent::StopGuard()
{
	ActiveTags.RemoveTag(AshboundTags::Action_Guarding);
	if (PostureComp)
	{
		PostureComp->SetGuardingState(false);
	}
}

bool UCombatStateComponent::TryStartDodge(FVector DodgeWorldDir)
{
	if (!CanStartAction() || !OwnerCharacter)
	{
		return false;
	}

	// Allow dodge-canceling out of Healing Gourd (explicitly cancels heal before granting heal HP).
	if (HasTag(AshboundTags::Action_Attacking) && bAttackCommitted && !bComboWindowOpen)
	{
		return false;
	}

	if (DodgeWorldDir.ContainsNaN())
	{
		return false;
	}

	FVector Dir = DodgeWorldDir.GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = OwnerCharacter->GetActorForwardVector().GetSafeNormal2D();
	}
	if (Dir.ContainsNaN() || Dir.IsNearlyZero())
	{
		return false;
	}

	const bool bIsPlayerPawn = OwnerCharacter && OwnerCharacter->IsPlayerControlled();
	if (bIsPlayerPawn && PostureComp && !PostureComp->HasStamina())
	{
		return false;
	}
	const bool bWasHealing = HasTag(AshboundTags::Action_Healing);
	PrepareActionTransition();
	if (bIsPlayerPawn && PostureComp)
	{
		PostureComp->TryConsumeStamina(20.0f);
	}
	bHealAppliedThisDrink = true;
	ActiveTags.AddTag(AshboundTags::Action_Dodging);
	AddStatusTag(AshboundTags::Status_IFrames);
	if (UWorld* World = GetWorld())
	{
		const uint64 DodgeGen = ActionGeneration;
		TWeakObjectPtr<UCombatStateComponent> WeakSelf(this);
		World->GetTimerManager().SetTimer(DodgeIFramesEndHandle, [WeakSelf, DodgeGen]()
		{
			if (WeakSelf.IsValid() && WeakSelf->ActionGeneration == DodgeGen && WeakSelf->HasTag(AshboundTags::Action_Dodging))
			{
				WeakSelf->RemoveStatusTag(AshboundTags::Status_IFrames);
			}
		}, 0.433f, false);
	}

	bDodgingTowardTarget = false;
	bMikiriWindowActive = false;
	if (CurrentTarget.IsValid() && OwnerCharacter)
	{
		FVector ToTarget = CurrentTarget->GetActorLocation() - OwnerCharacter->GetActorLocation();
		ToTarget.Z = 0.0f;
		if (!ToTarget.IsNearlyZero())
		{
			bDodgingTowardTarget = FVector::DotProduct(Dir, ToTarget.GetSafeNormal()) > 0.55f;
		}
	}

	if (OwnerCharacter)
	{
		if (UCharacterMovementComponent* MoveComp = OwnerCharacter->GetCharacterMovement())
		{
			if (!bDodgeFrictionApplied)
			{
				PreDodgeGroundFriction = MoveComp->GroundFriction;
				PreDodgeBrakingDecel = MoveComp->BrakingDecelerationWalking;
				bDodgeFrictionApplied = true;
			}
			MoveComp->GroundFriction = 1.15f;
			MoveComp->BrakingDecelerationWalking = 520.0f;
			MoveComp->Velocity.X = Dir.X * 1020.0f * ArmorRollSpeedMultiplier;
			MoveComp->Velocity.Y = Dir.Y * 1020.0f * ArmorRollSpeedMultiplier;
		}
		if (FeedbackData && GetWorld())
		{
			USoundBase* RollSFX = FeedbackData->RollClothSFX ? FeedbackData->RollClothSFX.Get() : FeedbackData->DashStepSFX.Get();
			if (RollSFX)
			{
				UGameplayStatics::PlaySoundAtLocation(GetWorld(), RollSFX, OwnerCharacter->GetActorLocation(), 0.72f * SFXVolumeScale, FMath::FRandRange(0.95f, 1.05f), 0.0f, FeedbackData->CombatAttenuation.Get());
			}
			if (FeedbackData->DodgeDustVFX)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), FeedbackData->DodgeDustVFX, OwnerCharacter->GetActorLocation() - FVector(0.0f, 0.0f, 84.0f), FRotator::ZeroRotator, FVector(0.65f));
			}
		}
		if (FeedbackData && OwnerCharacter->GetMesh() && OwnerCharacter->GetMesh()->GetAnimInstance())
		{
			// True Elden Ring 4-way directional roll selection + face roll direction so side rolls never moonwalk!
			UAnimMontage* ChosenDodge = FeedbackData->DodgeMontage.Get();
			const FVector Fwd = OwnerCharacter->GetActorForwardVector().GetSafeNormal2D();
			const FVector Right = OwnerCharacter->GetActorRightVector().GetSafeNormal2D();
			const float FwdDot = FVector::DotProduct(Fwd, Dir);
			const float RightDot = FVector::DotProduct(Right, Dir);
			bool bBackRollUsed = false;
			if (FwdDot < -0.55f && FeedbackData->DodgeBackMontage)
			{
				ChosenDodge = FeedbackData->DodgeBackMontage.Get();
				bBackRollUsed = true;
			}
			else if (RightDot > 0.55f && FeedbackData->DodgeRightMontage)
			{
				ChosenDodge = FeedbackData->DodgeRightMontage.Get();
			}
			else if (RightDot < -0.55f && FeedbackData->DodgeLeftMontage)
			{
				ChosenDodge = FeedbackData->DodgeLeftMontage.Get();
			}
			if (!bBackRollUsed && !Dir.IsNearlyZero())
			{
				OwnerCharacter->SetActorRotation(FRotator(0.0f, Dir.Rotation().Yaw, 0.0f));
			}
			if (ChosenDodge)
			{
				OwnerCharacter->GetMesh()->GetAnimInstance()->Montage_Play(ChosenDodge, FMath::Clamp(ArmorRollSpeedMultiplier, 0.85f, 1.28f));
			}
		}
		else if (bWasHealing)
		{
			StopAllOwnerMontages(0.06f);
		}
	}

	// Match Elden Ring medium-load roll cadence (~0.433s i-frames + ~0.13s recovery tail before full action cancel).
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	SetActionDeadline(Now + 0.56);
	return true;
}

bool UCombatStateComponent::TryStartHeal()
{
	if (!CanStartAction() || HasTag(AshboundTags::Action_Attacking) || HasTag(AshboundTags::Action_Healing))
	{
		return false;
	}
	if (!PostureComp || PostureComp->GetHealth() >= PostureComp->MaxHealth || (bConsumeGourdOnStart && !PostureComp->TryConsumeGourdCharge()))
	{
		return false;
	}

	PrepareActionTransition();
	ActiveTags.AddTag(AshboundTags::Action_Healing);
	bHealAppliedThisDrink = false;

	bool bMontageStarted = false;
	if (OwnerCharacter && FeedbackData && FeedbackData->HealDrinkMontage)
	{
		if (UAnimInstance* AnimInst = OwnerCharacter->GetMesh() ? OwnerCharacter->GetMesh()->GetAnimInstance() : nullptr)
		{
			const float Played = AnimInst->Montage_Play(FeedbackData->HealDrinkMontage, 1.0f);
			if (Played > 0.0f)
			{
				bMontageStarted = true;
				const uint64 GenToken = ActionGeneration;
				FOnMontageEnded HealEndDelegate;
				HealEndDelegate.BindWeakLambda(this, [this, GenToken](UAnimMontage* EndedMontage, bool bInterrupted)
				{
					if (ActionGeneration == GenToken && HasTag(AshboundTags::Action_Healing))
					{
						if (bInterrupted)
						{
							InterruptCurrentAction();
						}
						else
						{
							FinishActiveAction(GenToken);
						}
					}
				});
				AnimInst->Montage_SetEndDelegate(HealEndDelegate, FeedbackData->HealDrinkMontage);
			}
		}
	}

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	SetActionDeadline(bMontageStarted ? 0.0 : (Now + 0.75));
	return true;
}

bool UCombatStateComponent::IsPerformingDeathblow() const
{
	return HasTag(AshboundTags::Action_Deathblow);
}

float UCombatStateComponent::GetDeathblowElapsedRealTime() const
{
	if (!HasTag(AshboundTags::Action_Deathblow) || DeathblowStartWallTime <= 0.0)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, static_cast<float>(FPlatformTime::Seconds() - DeathblowStartWallTime));
}

void UCombatStateComponent::ExtendPostureBreakWindow(double MinEndWorldTime)
{
	if (MinEndWorldTime > PostureBreakEndWorldTime)
	{
		PostureBreakEndWorldTime = MinEndWorldTime;
	}
}

bool UCombatStateComponent::TryStartDeathblow(AActor* Victim)
{
	if (!Victim || !OwnerCharacter || !CanStartAction())
	{
		return false;
	}

	UPostureComponent* VictimPosture = Victim->FindComponentByClass<UPostureComponent>();
	if (!VictimPosture || !VictimPosture->IsAlive())
	{
		return false;
	}

	const float Dist = FVector::Dist(OwnerCharacter->GetActorLocation(), Victim->GetActorLocation());
	if (Dist > DeathblowMaxRange)
	{
		return false;
	}

	bool bStealthBackstab = false;
	if (!VictimPosture->IsPostureBroken())
	{
		const UCombatStateComponent* VictimState = Victim->FindComponentByClass<UCombatStateComponent>();
		const FVector VictimToAttacker = (OwnerCharacter->GetActorLocation() - Victim->GetActorLocation()).GetSafeNormal2D();
		const float BehindDot = FVector::DotProduct(Victim->GetActorForwardVector().GetSafeNormal2D(), VictimToAttacker);
		const bool bVictimBusy = VictimState && (VictimState->HasTag(AshboundTags::Action_Attacking) || VictimState->HasTag(AshboundTags::Action_Guarding));
		const AAshboundBossCharacter* VictimBoss = Cast<AAshboundBossCharacter>(Victim);
		const bool bVictimIsBoss = (VictimBoss != nullptr);
		const bool bVictimAlerted = (VictimBoss && VictimBoss->GetCombatAIComponent() && VictimBoss->GetCombatAIComponent()->HasEncounterStarted())
			|| (VictimState && VictimState->GetCurrentTarget() != nullptr);
		if (BehindDot <= -0.35f && !bVictimBusy && !(bVictimIsBoss && bVictimAlerted))
		{
			bStealthBackstab = true;
		}
		else
		{
			return false;
		}
	}

	PrepareActionTransition();
	if (bStealthBackstab)
	{
		VictimPosture->ApplyPostureDamage(VictimPosture->MaxPosture, true);
	}
	ActiveTags.AddTag(AshboundTags::Action_Deathblow);
	AddStatusTag(AshboundTags::Status_Invulnerable);
	PendingDeathblowVictim = Victim;
	ActiveDeathblowVictim = Victim;
	DeathblowStartWallTime = FPlatformTime::Seconds();
	bDeathblowImpactTriggered = false;
	bDeathblowIsBackstab = bStealthBackstab;

	// Snap both actors cleanly into paired cinematic alignment (works even for non-root-motion Paragon finishers).
	FVector DirFromVictim = (OwnerCharacter->GetActorLocation() - Victim->GetActorLocation()).GetSafeNormal2D();
	if (DirFromVictim.IsNearlyZero())
	{
		DirFromVictim = Victim->GetActorForwardVector().GetSafeNormal2D();
	}
	const float PairedOffset = FMath::Max(DeathblowWarpOffset, 108.0f);
	const FVector WarpLocation = Victim->GetActorLocation() + DirFromVictim * PairedOffset;
	const FRotator WarpRotation = (-DirFromVictim).Rotation();

	if (!WarpLocation.ContainsNaN())
	{
		FHitResult SnapHit;
		OwnerCharacter->SetActorLocationAndRotation(WarpLocation, WarpRotation, true, &SnapHit, ETeleportType::TeleportPhysics);
	}
	if (UCharacterMovementComponent* OwnerMove = OwnerCharacter->GetCharacterMovement())
	{
		OwnerMove->StopMovementImmediately();
	}

	if (UCombatStateComponent* VictimState = Victim->FindComponentByClass<UCombatStateComponent>())
	{
		const double VictimNow = Victim->GetWorld() ? Victim->GetWorld()->GetTimeSeconds() : 0.0;
		VictimState->ExtendPostureBreakWindow(VictimNow + FMath::Max(3.0, static_cast<double>(PostureBrokenDurationSec)));
		if (!bStealthBackstab)
		{
			Victim->SetActorRotation(DirFromVictim.Rotation());
		}
		if (ACharacter* VictimChar = Cast<ACharacter>(Victim))
		{
			if (UCharacterMovementComponent* VictimMove = VictimChar->GetCharacterMovement())
			{
				VictimMove->StopMovementImmediately();
			}
			if (!bStealthBackstab && VictimState->FeedbackData && VictimState->FeedbackData->PostureBrokenMontage &&
				VictimChar->GetMesh() && VictimChar->GetMesh()->GetAnimInstance())
			{
				UAnimInstance* VictimAnimInst = VictimChar->GetMesh()->GetAnimInstance();
				if (!VictimAnimInst->Montage_IsPlaying(VictimState->FeedbackData->PostureBrokenMontage))
				{
					VictimAnimInst->Montage_Play(VictimState->FeedbackData->PostureBrokenMontage, 1.0f);
				}
			}
		}
	}

	if (UMotionWarpingComponent* Warping = OwnerCharacter->FindComponentByClass<UMotionWarpingComponent>())
	{
		Warping->AddOrUpdateWarpTargetFromLocationAndRotation(TEXT("DeathblowTarget"), WarpLocation, WarpRotation);
	}

	bool bMontageStarted = false;
	if (FeedbackData && FeedbackData->DeathblowAttackerMontage && OwnerCharacter->GetMesh() && OwnerCharacter->GetMesh()->GetAnimInstance())
	{
		UAnimInstance* AnimInst = OwnerCharacter->GetMesh()->GetAnimInstance();
		const float Played = AnimInst->Montage_Play(FeedbackData->DeathblowAttackerMontage, 1.0f);
		if (Played > 0.0f)
		{
			bMontageStarted = true;
			const uint64 GenToken = ActionGeneration;
			FOnMontageEnded DeathblowEndDelegate;
			DeathblowEndDelegate.BindWeakLambda(this, [this, GenToken](UAnimMontage* EndedMontage, bool bInterrupted)
			{
				if (ActionGeneration == GenToken && HasTag(AshboundTags::Action_Deathblow))
				{
					if (bInterrupted)
					{
						InterruptCurrentAction();
					}
					else
					{
						FinishActiveAction(GenToken);
					}
				}
			});
			AnimInst->Montage_SetEndDelegate(DeathblowEndDelegate, FeedbackData->DeathblowAttackerMontage);
		}
	}

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	SetActionDeadline(bMontageStarted ? 0.0 : (Now + 1.40));
	return true;
}

void UCombatStateComponent::ExecutePendingDeathblowCollapse()
{
	if (bDeathblowImpactTriggered)
	{
		return;
	}
	AActor* Victim = PendingDeathblowVictim.Get();
	if (!Victim || (OwnerCharacter && FVector::Dist(OwnerCharacter->GetActorLocation(), Victim->GetActorLocation()) > DeathblowMaxRange * 1.45f))
	{
		bDeathblowImpactTriggered = true;
		PendingDeathblowVictim.Reset();
		return;
	}
	PendingDeathblowVictim.Reset();

	UPostureComponent* VictimPosture = Victim->FindComponentByClass<UPostureComponent>();
	if (!VictimPosture || !VictimPosture->IsAlive() || !VictimPosture->IsPostureBroken())
	{
		bDeathblowImpactTriggered = true;
		return;
	}
	bDeathblowImpactTriggered = true;
	VictimPosture->ConsumeDeathblowNode();
	const bool bVictimDied = !VictimPosture->IsAlive();

	const FVector ImpactPoint = OwnerCharacter
		? (FMath::Lerp(OwnerCharacter->GetActorLocation(), Victim->GetActorLocation(), 0.62f) + FVector(0.0f, 0.0f, 28.0f))
		: (Victim->GetActorLocation() + FVector(0.0f, 0.0f, 28.0f));

	// Let HandleActorDied own lethal DeathMontage; only play victim collapse montage when victim survives (Phase 1 break).
	if (!bVictimDied)
	{
		if (UCombatStateComponent* VictimState = Victim->FindComponentByClass<UCombatStateComponent>())
		{
			VictimState->RemoveStatusTag(AshboundTags::Status_PostureBroken);
			const UCombatFeedbackDataAsset* VictimFeedback = VictimState->FeedbackData ? VictimState->FeedbackData.Get() : FeedbackData.Get();
			if (VictimFeedback && VictimFeedback->DeathblowVictimCollapseMontage)
			{
				if (const ACharacter* VictimChar = Cast<ACharacter>(Victim))
				{
					if (UAnimInstance* AnimInst = VictimChar->GetMesh() ? VictimChar->GetMesh()->GetAnimInstance() : nullptr)
					{
						AnimInst->Montage_Play(VictimFeedback->DeathblowVictimCollapseMontage, 1.0f);
					}
				}
			}
		}
	}

	if (FeedbackData)
	{
		if (GetWorld())
		{
			if (FeedbackData->DeathblowVFX)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), FeedbackData->DeathblowVFX, ImpactPoint);
			}
			else
			{
				if (FeedbackData->FleshHitVFX)
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), FeedbackData->FleshHitVFX, ImpactPoint);
				}
				if (FeedbackData->HammerSlamImpactVFX)
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), FeedbackData->HammerSlamImpactVFX, ImpactPoint, FRotator::ZeroRotator, FVector(0.75f));
				}
			}
		}
		if (FeedbackData->DeathblowSFX && GetWorld())
		{
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), FeedbackData->DeathblowSFX, ImpactPoint, 1.02f * SFXVolumeScale, 1.0f, 0.0f, FeedbackData->CombatAttenuation.Get());
		}
		if (FeedbackData->HeavyHitCameraShake && OwnerCharacter)
		{
			if (APlayerController* PC = Cast<APlayerController>(OwnerCharacter->GetController()))
			{
				const AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(PC);
				PC->ClientStartCameraShake(FeedbackData->HeavyHitCameraShake, 1.6f * (AshPC ? AshPC->GetCameraShakeScale() : 1.0f));
			}
		}
	}
}

bool UCombatStateComponent::TryStartJumpKick()
{
	if (!OwnerCharacter || !CanStartAction())
	{
		return false;
	}
	const UCharacterMovementComponent* MoveComp = OwnerCharacter->GetCharacterMovement();
	if (!MoveComp || !MoveComp->IsFalling())
	{
		return false;
	}

	const bool bIsPlayerPawn = OwnerCharacter && OwnerCharacter->IsPlayerControlled();
	if (bIsPlayerPawn && PostureComp && !PostureComp->HasStamina())
	{
		return false;
	}

	PrepareActionTransition();
	if (bIsPlayerPawn && PostureComp)
	{
		PostureComp->TryConsumeStamina(16.0f);
	}
	ActiveTags.AddTag(AshboundTags::Action_JumpKick);

	float KickDeadline = 0.52f;
	if (FeedbackData && FeedbackData->JumpKickMontage && OwnerCharacter->GetMesh() && OwnerCharacter->GetMesh()->GetAnimInstance())
	{
		const float Played = OwnerCharacter->GetMesh()->GetAnimInstance()->Montage_Play(FeedbackData->JumpKickMontage, 1.0f);
		if (Played > 0.0f)
		{
			KickDeadline = FMath::Clamp(Played, 0.42f, 0.72f);
		}
	}

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	SetActionDeadline(Now + static_cast<double>(KickDeadline));
	return true;
}

void UCombatStateComponent::ResetToIdle()
{
	ClearFallbackTraceTimers();
	RestoreDodgeFriction();
	StopAllOwnerMontages(0.05f);
	++ActionGeneration;
	++PerilousWarningGeneration;
	++HitStunGeneration;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PerilousClearHandle);
		World->GetTimerManager().ClearTimer(HitStunClearHandle);
		World->GetTimerManager().ClearTimer(ParryGlintCueHandle);
		World->GetTimerManager().ClearTimer(ResurrectInvulnHandle);
	}
	ActiveTags.Reset();
	PendingDeathblowVictim.Reset();
	ComboIndex = 0;
	LastLightAttackEndWorldTime = 0.0;
	ActiveAttackId = NAME_None;
	bAttackCommitted = false;
	bComboWindowOpen = false;
	bMikiriWindowActive = false;
	bDodgingTowardTarget = false;
	bHealAppliedThisDrink = false;
	SetActionDeadline(0.0);
	PostureBreakEndWorldTime = 0.0;
	if (OwnerCharacter)
	{
		if (UCharacterMovementComponent* MoveComp = OwnerCharacter->GetCharacterMovement())
		{
			MoveComp->SetMovementMode(MOVE_Walking);
		}
		if (UCapsuleComponent* Cap = OwnerCharacter->GetCapsuleComponent())
		{
			Cap->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		}
	}
	RestoreHitstop();
	if (WeaponTraceComp && WeaponTraceComp->IsSwingActive())
	{
		WeaponTraceComp->EndSwingTrace();
	}
	if (PostureComp)
	{
		PostureComp->RestoreAll();
	}
}

void UCombatStateComponent::DeliverBladeHitTo(AActor* DefenderActor, const FVector& HitLocation, FName AttackId)
{
	if (!DefenderActor)
	{
		return;
	}

	const FAttackFrameDataRow* Row = FindAttackRow(AttackId);
	FAttackFrameDataRow DefaultRow;
	FAttackFrameDataRow EffectiveRow = Row ? *Row : DefaultRow;
	EffectiveRow.HealthDamage *= (WeaponDamageMultiplier * StrengthDamageMultiplier);
	EffectiveRow.PostureDamage *= WeaponPostureMultiplier;
	EffectiveRow.BlockedPostureDamage *= WeaponPostureMultiplier;
	if (EquippedWeapon == EPlayerWeaponType::WarHammer)
	{
		EffectiveRow.HitstopDuration += 0.032f;
		EffectiveRow.HitPushbackImpulse *= 1.28f;
	}
	else if (EquippedWeapon == EPlayerWeaponType::BattleAxe)
	{
		EffectiveRow.HitstopDuration += 0.018f;
		EffectiveRow.HitPushbackImpulse *= 1.14f;
	}

	UCombatStateComponent* DefenderCombat = DefenderActor->FindComponentByClass<UCombatStateComponent>();
	if (!DefenderCombat)
	{
		if (UPostureComponent* DefenderPosture = DefenderActor->FindComponentByClass<UPostureComponent>())
		{
			DefenderPosture->ApplyHealthDamage(EffectiveRow.HealthDamage);
		}
		return;
	}

	const FResolveHitResult Result = DefenderCombat->ReceiveBladeHit(GetOwner(), EffectiveRow, HitLocation);

	// Apply attacker-side posture damage on Deflect / Mikiri / Jump-Kick
	if (Result.AttackerPostureDamage > 0.0f && PostureComp)
	{
		PostureComp->ApplyPostureDamage(Result.AttackerPostureDamage, true);
	}

	// Recoil non-armored attacker on Deflect / Mikiri / Jump-Kick
	if ((Result.Outcome == EResolveHitOutcome::Deflected || Result.Outcome == EResolveHitOutcome::MikiriCountered || Result.Outcome == EResolveHitOutcome::JumpKickCountered) &&
		!EffectiveRow.bAttackerHasSuperArmor && (!PostureComp || PostureComp->IsAlive()))
	{
		InterruptCurrentAction();
		if (OwnerCharacter && FeedbackData && FeedbackData->DeflectRecoilMontage)
		{
			if (UAnimInstance* AnimInst = OwnerCharacter->GetMesh() ? OwnerCharacter->GetMesh()->GetAnimInstance() : nullptr)
			{
				AnimInst->Montage_Play(FeedbackData->DeflectRecoilMontage, 1.0f);
			}
		}
	}

	if (Result.HitstopDuration > 0.0f)
	{
		TriggerActorHitstop(DefenderActor, Result.HitstopDuration);
	}
}

FResolveHitResult UCombatStateComponent::ReceiveBladeHit(
	AActor* AttackerActor,
	const FAttackFrameDataRow& AttackRow,
	const FVector& HitLocation)
{
	if ((PostureComp && !PostureComp->IsAlive()) || HasTag(AshboundTags::Status_Dead))
	{
		FResolveHitResult IgnoredResult;
		IgnoredResult.Outcome = EResolveHitOutcome::Ignored;
		return IgnoredResult;
	}

	FDefenderCombatState DefState;
	DefState.bIsAlive = true;
	DefState.bIsInvulnerable = HasTag(AshboundTags::Status_Invulnerable);
	DefState.bHasIFrames = HasTag(AshboundTags::Status_IFrames);
	DefState.bIsGuarding = HasTag(AshboundTags::Action_Guarding);
	DefState.bIsAirborne = (OwnerCharacter && OwnerCharacter->GetCharacterMovement()) ? OwnerCharacter->GetCharacterMovement()->IsFalling() : false;
	DefState.bIsPerformingJumpKick = HasTag(AshboundTags::Action_JumpKick);
	DefState.bIsDodgingTowardAttacker = bDodgingTowardTarget;
	DefState.bIsInMikiriWindow = bMikiriWindowActive;
	DefState.bIsHealing = HasTag(AshboundTags::Action_Healing);
	DefState.bAllowDeflect = bEnableSekiroDeflect;
	DefState.HitTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	if (InputBufferComp)
	{
		DefState.GuardPressedTime = InputBufferComp->GetLastGuardPressTime();
		DefState.EffectiveDeflectWindowSec = InputBufferComp->GetEffectiveDeflectWindowSec();
	}
	else
	{
		DefState.GuardPressedTime = AIGuardPressedTime;
		DefState.EffectiveDeflectWindowSec = 0.16f;
	}

	if (AttackerActor && GetOwner())
	{
		const FVector ToAttacker = (AttackerActor->GetActorLocation() - GetOwner()->GetActorLocation()).GetSafeNormal2D();
		const FVector Fwd = GetOwner()->GetActorForwardVector().GetSafeNormal2D();
		DefState.bFacingAttacker = FVector::DotProduct(Fwd, ToAttacker) >= -0.35f;
	}

	const float CurPosture = PostureComp ? PostureComp->GetPosture() : 0.0f;
	const float MaxPosture = PostureComp ? PostureComp->MaxPosture : 100.0f;
	const FResolveHitResult Res = AshboundCombat::ResolveHit(AttackRow.ToAttackSpec(), DefState, CurPosture, MaxPosture);

	if (GetWorld())
	{
		if (UCombatDebugSubsystem* DebugSub = GetWorld()->GetSubsystem<UCombatDebugSubsystem>())
		{
			DebugSub->RecordResolutionEvent(AttackerActor, GetOwner(), Res.Outcome, DefState.HitTime - DefState.GuardPressedTime);
		}
	}

	if (Res.Outcome == EResolveHitOutcome::Ignored)
	{
		return Res;
	}

	if (PostureComp)
	{
		if (Res.DefenderHealthDamage > 0.0f)
		{
			PostureComp->ApplyHealthDamage(Res.DefenderHealthDamage * ArmorDamageTakenMultiplier);
		}
		if (Res.DefenderPostureDamage > 0.0f)
		{
			const bool bAllowBreak = (Res.Outcome != EResolveHitOutcome::Deflected);
			PostureComp->ApplyPostureDamage(Res.DefenderPostureDamage * ArmorPostureTakenMultiplier, bAllowBreak);
		}
	}

	const bool bStillAlive = !PostureComp || PostureComp->IsAlive();
	if (bStillAlive)
	{
		if (Res.bInterruptDefenderAction)
		{
			InterruptCurrentAction();
			if (OwnerCharacter && FeedbackData && FeedbackData->HitReactMontage)
			{
				if (UAnimInstance* AnimInst = OwnerCharacter->GetMesh() ? OwnerCharacter->GetMesh()->GetAnimInstance() : nullptr)
				{
					AnimInst->Montage_Play(FeedbackData->HitReactMontage, 1.0f);
				}
			}
		}
		else if (Res.Outcome == EResolveHitOutcome::Deflected || Res.Outcome == EResolveHitOutcome::MikiriCountered)
		{
			if (Res.Outcome == EResolveHitOutcome::MikiriCountered)
			{
				InterruptCurrentAction();
				if (AttackerActor)
				{
					const FVector ToAttacker = (AttackerActor->GetActorLocation() - OwnerCharacter->GetActorLocation()).GetSafeNormal2D();
					if (!ToAttacker.IsNearlyZero())
					{
						OwnerCharacter->SetActorRotation(ToAttacker.Rotation());
						OwnerCharacter->LaunchCharacter(ToAttacker * 240.0f, true, false);
					}
				}
			}
			if (OwnerCharacter && FeedbackData)
			{
				UAnimMontage* ParryAnim = FeedbackData->ParrySuccessMontage ? FeedbackData->ParrySuccessMontage.Get() : FeedbackData->DeflectRecoilMontage.Get();
				if (ParryAnim)
				{
					if (UAnimInstance* AnimInst = OwnerCharacter->GetMesh() ? OwnerCharacter->GetMesh()->GetAnimInstance() : nullptr)
					{
						AnimInst->Montage_Play(ParryAnim, 1.0f);
					}
				}
			}
		}

		if (Res.PushbackImpulse > 0.0f && OwnerCharacter && AttackerActor)
		{
			const FVector PushDir = (OwnerCharacter->GetActorLocation() - AttackerActor->GetActorLocation()).GetSafeNormal2D();
			OwnerCharacter->LaunchCharacter(PushDir * Res.PushbackImpulse, true, false);
		}
	}

	bool bAttackerUsedHammer = false;
	bool bAttackerUsedHeavyWeapon = false;
	if (AttackerActor)
	{
		if (const UCombatStateComponent* AttackerState = AttackerActor->FindComponentByClass<UCombatStateComponent>())
		{
			bAttackerUsedHammer = (AttackerState->GetEquippedWeapon() == EPlayerWeaponType::WarHammer);
			bAttackerUsedHeavyWeapon = bAttackerUsedHammer || (AttackerState->GetEquippedWeapon() == EPlayerWeaponType::BattleAxe);
		}
	}
	SpawnFeedback(Res.Outcome, HitLocation, bAttackerUsedHammer, AttackRow.AttackId, bAttackerUsedHeavyWeapon);
	OnCombatHitResolved.Broadcast(Res.Outcome, AttackerActor, HitLocation);
	return Res;
}

void UCombatStateComponent::SpawnFeedback(EResolveHitOutcome Outcome, const FVector& Location, bool bAttackerUsedHammer, FName AttackId, bool bAttackerUsedHeavyWeapon)
{
	if (!GetWorld())
	{
		return;
	}

	if (UCombatDebugSubsystem::IsDebugEnabled())
	{
		const FColor DebugColor = (Outcome == EResolveHitOutcome::Deflected || Outcome == EResolveHitOutcome::MikiriCountered)
			? FColor::Orange
			: (Outcome == EResolveHitOutcome::Blocked ? FColor::Yellow : FColor::Red);
		DrawDebugSphere(GetWorld(), Location, 22.0f, 10, DebugColor, false, 0.35f);
	}

	if (!FeedbackData)
	{
		return;
	}

	UNiagaraSystem* Vfx = nullptr;
	USoundBase* Sfx = nullptr;
	TSubclassOf<UCameraShakeBase> ShakeClass = nullptr;

	switch (Outcome)
	{
	case EResolveHitOutcome::Deflected:
		Vfx = FeedbackData->DeflectSparkVFX;
		Sfx = FeedbackData->DeflectClangSFX;
		ShakeClass = FeedbackData->DeflectCameraShake;
		break;
	case EResolveHitOutcome::MikiriCountered:
		Vfx = FeedbackData->DeflectSparkVFX;
		Sfx = FeedbackData->MikiriStompSFX ? FeedbackData->MikiriStompSFX : FeedbackData->DeflectClangSFX;
		ShakeClass = FeedbackData->HeavyHitCameraShake;
		break;
	case EResolveHitOutcome::Blocked:
		Vfx = FeedbackData->BlockSparkVFX;
		Sfx = FeedbackData->BlockThudSFX;
		break;
	case EResolveHitOutcome::Hit:
	case EResolveHitOutcome::JumpKickCountered:
		Vfx = FeedbackData->FleshHitVFX;
		Sfx = (bAttackerUsedHammer && FeedbackData->HammerImpactSFX)
			? FeedbackData->HammerImpactSFX.Get()
			: FeedbackData->FleshSlashSFX.Get();
		if (bAttackerUsedHammer)
		{
			ShakeClass = FeedbackData->HammerSlamCameraShake
				? FeedbackData->HammerSlamCameraShake
				: TSubclassOf<UCameraShakeBase>(UAshboundHammerSlamCameraShake::StaticClass());
		}
		else if (bAttackerUsedHeavyWeapon)
		{
			ShakeClass = FeedbackData->AxeHitCameraShake
				? FeedbackData->AxeHitCameraShake
				: TSubclassOf<UCameraShakeBase>(UAshboundAxeHitCameraShake::StaticClass());
		}
		else
		{
			const bool bHeavySword = (AttackId == TEXT("Player_HeavyAttack") || AttackId == TEXT("Player_ChargeAttack") || AttackId == TEXT("Player_ChargedThrust") || AttackId == TEXT("Boss_AerialSlam"));
			ShakeClass = bHeavySword
				? FeedbackData->HeavyHitCameraShake
				: (FeedbackData->DeflectCameraShake ? FeedbackData->DeflectCameraShake : TSubclassOf<UCameraShakeBase>(UAshboundDeflectCameraShake::StaticClass()));
		}
		break;
	default:
		break;
	}

	if (Vfx)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Vfx, Location);
	}
	if (bAttackerUsedHammer && (Outcome == EResolveHitOutcome::Hit || Outcome == EResolveHitOutcome::JumpKickCountered) && FeedbackData->HammerSlamImpactVFX)
	{
		float ImpactScale = 0.55f;
		if (AttackId == TEXT("Player_ChargeAttack"))
		{
			ImpactScale = 0.90f;
		}
		else if (AttackId == TEXT("Player_HeavyAttack") || AttackId == TEXT("Player_ChargedThrust") || AttackId == TEXT("Player_CombatArt_Whirlwind"))
		{
			ImpactScale = 0.72f;
		}
		// Short delayed ground-shock pulse sells the brutal weight of the War Hammer!
		const FVector ShockLoc = Location;
		UNiagaraSystem* ShockVFX = FeedbackData->HammerSlamImpactVFX.Get();
		TWeakObjectPtr<UCombatStateComponent> WeakSelf(this);
		GetWorld()->GetTimerManager().ClearTimer(HammerShockHandle);
		GetWorld()->GetTimerManager().SetTimer(HammerShockHandle, [WeakSelf, ShockVFX, ShockLoc, ImpactScale]()
		{
			if (WeakSelf.IsValid() && WeakSelf->GetWorld() && ShockVFX)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(WeakSelf->GetWorld(), ShockVFX, ShockLoc, FRotator::ZeroRotator, FVector(ImpactScale));
			}
		}, 0.055f, false);
	}
	// Ground rubble dust puff on heavy/charge slams for both War Hammer and Battle Axe (pure Niagara)!
	if (bAttackerUsedHeavyWeapon && (Outcome == EResolveHitOutcome::Hit || Outcome == EResolveHitOutcome::JumpKickCountered) &&
		FeedbackData->DodgeDustVFX && (AttackId == TEXT("Player_HeavyAttack") || AttackId == TEXT("Player_ChargeAttack")))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), FeedbackData->DodgeDustVFX, Location - FVector(0.0f, 0.0f, 55.0f), FRotator::ZeroRotator, FVector(0.85f));
	}
	// Restrained, grounded pain cues: bosses use a 3.6s cooldown and 25% chance;
	// other characters use a 2.8s cooldown and 28% chance.
	if ((Outcome == EResolveHitOutcome::Hit || Outcome == EResolveHitOutcome::JumpKickCountered) && OwnerCharacter)
	{
		USoundBase* VocalSFX = OwnerCharacter->IsPlayerControlled()
			? FeedbackData->HurtEffortSFX.Get()
			: (FeedbackData->HurtEffortSFX ? FeedbackData->HurtEffortSFX.Get() : FeedbackData->EnemyGruntSFX.Get());
		if (VocalSFX)
		{
			const bool bIsBossOwner = Cast<AAshboundBossCharacter>(OwnerCharacter) != nullptr;
			const double NowGrunt = GetWorld()->GetTimeSeconds();
			const double Cooldown = bIsBossOwner ? 3.60 : 2.80;
			const float Chance = bIsBossOwner ? 0.25f : 0.28f;
			if ((NowGrunt - LastGruntWorldTime) >= Cooldown && FMath::FRand() < Chance)
			{
				LastGruntWorldTime = NowGrunt;
				const float VocalVol = bIsBossOwner ? 0.16f : 0.20f;
				UGameplayStatics::PlaySoundAtLocation(GetWorld(), VocalSFX, Location, VocalVol * SFXVolumeScale, FMath::FRandRange(0.94f, 1.03f), 0.0f, FeedbackData->CombatAttenuation.Get());
			}
		}
	}
	if (Sfx)
	{
		const float Pitch = bAttackerUsedHammer ? FMath::FRandRange(0.94f, 1.02f)
			: (bAttackerUsedHeavyWeapon ? FMath::FRandRange(0.95f, 1.03f) : FMath::FRandRange(0.95f, 1.06f));
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), Sfx, Location, (bAttackerUsedHammer ? 1.24f : 1.12f) * SFXVolumeScale, Pitch, 0.0f, FeedbackData->CombatAttenuation.Get());
	}
	if (ShakeClass)
	{
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			const float ShakeScale = bAttackerUsedHammer
				? ((AttackId == TEXT("Player_ChargeAttack") || AttackId == TEXT("Player_HeavyAttack")) ? 1.75f : 1.35f)
				: (bAttackerUsedHeavyWeapon ? 1.20f : 0.92f);
			const AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(PC);
			PC->ClientStartCameraShake(ShakeClass, ShakeScale * (AshPC ? AshPC->GetCameraShakeScale() : 1.0f));
		}
	}
}

void UCombatStateComponent::TriggerActorHitstop(AActor* OtherActor, float DurationSec)
{
	if (DurationSec <= 0.0f)
	{
		return;
	}
	const double EndWall = FPlatformTime::Seconds() + static_cast<double>(DurationSec);

	if (GetOwner())
	{
		if (!bHitstopActive)
		{
			PreHitstopTimeDilation = GetOwner()->CustomTimeDilation;
		}
		GetOwner()->CustomTimeDilation = 0.03f;
		bHitstopActive = true;
		HitstopEndWallTime = FMath::Max(HitstopEndWallTime, EndWall);
	}

	if (OtherActor)
	{
		if (UCombatStateComponent* OtherCombat = OtherActor->FindComponentByClass<UCombatStateComponent>())
		{
			if (!OtherCombat->bHitstopActive)
			{
				OtherCombat->PreHitstopTimeDilation = OtherActor->CustomTimeDilation;
			}
			OtherActor->CustomTimeDilation = 0.03f;
			OtherCombat->bHitstopActive = true;
			OtherCombat->HitstopEndWallTime = FMath::Max(OtherCombat->HitstopEndWallTime, EndWall);
		}
	}
}

void UCombatStateComponent::BroadcastPerilousTelegraph(EPerilousType Type, AActor* SourceActor)
{
	if (Type == EPerilousType::None)
	{
		return;
	}

	AddStatusTag(AshboundTags::Status_PerilousWarning);
	OnPerilousTelegraph.Broadcast(Type, SourceActor);

	if (FeedbackData && FeedbackData->PerilousAlertSFX && GetWorld() && GetOwner())
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), FeedbackData->PerilousAlertSFX, GetOwner()->GetActorLocation(), 0.56f * SFXVolumeScale, 0.96f, 0.0f, FeedbackData->CombatAttenuation.Get());
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PerilousClearHandle);
		const uint64 WarnToken = ++PerilousWarningGeneration;
		TWeakObjectPtr<UCombatStateComponent> WeakSelf(this);
		World->GetTimerManager().SetTimer(PerilousClearHandle, [WeakSelf, WarnToken]()
		{
			if (WeakSelf.IsValid() && WeakSelf->PerilousWarningGeneration == WarnToken)
			{
				WeakSelf->RemoveStatusTag(AshboundTags::Status_PerilousWarning);
			}
		}, 0.65f, false);
	}
}

void UCombatStateComponent::BroadcastIncomingAttackTelegraph(AActor* Attacker, FName AttackId, EPerilousType Type, float StartupSec)
{
	OnIncomingAttackTelegraph.Broadcast(Attacker, AttackId, Type, StartupSec);
}

bool UCombatStateComponent::TryPlayProstheticCastAnimation()
{
	if (!OwnerCharacter || !FeedbackData || !FeedbackData->ProstheticCastMontage || !CanStartAction())
	{
		return false;
	}
	if (UAnimInstance* AnimInst = OwnerCharacter->GetMesh() ? OwnerCharacter->GetMesh()->GetAnimInstance() : nullptr)
	{
		return AnimInst->Montage_Play(FeedbackData->ProstheticCastMontage, 1.0f) > 0.0f;
	}
	return false;
}

void UCombatStateComponent::HandlePostureBroken(AActor* BrokenActor)
{
	InterruptCurrentAction();
	StopGuard();
	AddStatusTag(AshboundTags::Status_PostureBroken);

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	PostureBreakEndWorldTime = Now + static_cast<double>(PostureBrokenDurationSec);

	if (OwnerCharacter && FeedbackData && FeedbackData->PostureBrokenMontage)
	{
		if (UAnimInstance* AnimInst = OwnerCharacter->GetMesh() ? OwnerCharacter->GetMesh()->GetAnimInstance() : nullptr)
		{
			AnimInst->Montage_Play(FeedbackData->PostureBrokenMontage, 1.0f);
		}
	}
	if (GetWorld() && OwnerCharacter && FeedbackData)
	{
		if (FeedbackData->PoiseBreakSFX)
		{
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), FeedbackData->PoiseBreakSFX, OwnerCharacter->GetActorLocation(), 0.98f * SFXVolumeScale, FMath::FRandRange(0.97f, 1.03f), 0.0f, FeedbackData->CombatAttenuation.Get());
		}
		if (FeedbackData->HeavyHitCameraShake)
		{
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				const AAshboundPlayerController* AshPC = Cast<AAshboundPlayerController>(PC);
				PC->ClientStartCameraShake(FeedbackData->HeavyHitCameraShake, 1.55f * (AshPC ? AshPC->GetCameraShakeScale() : 1.0f));
			}
		}
	}
}

void UCombatStateComponent::HandleActorDied(AActor* DeadActor)
{
	const bool bWasAlreadyDead = HasTag(AshboundTags::Status_Dead);
	InterruptCurrentAction();
	StopGuard();
	RestoreHitstop();
	RemoveStatusTag(AshboundTags::Status_PerilousWarning);
	RemoveStatusTag(AshboundTags::Status_HitStun);
	++PerilousWarningGeneration;
	++HitStunGeneration;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PerilousClearHandle);
		World->GetTimerManager().ClearTimer(HitStunClearHandle);
		World->GetTimerManager().ClearTimer(ParryGlintCueHandle);
		World->GetTimerManager().ClearTimer(ResurrectInvulnHandle);
	}
	AddStatusTag(AshboundTags::Status_Dead);
	PostureBreakEndWorldTime = 0.0;

	// Award Ash/Runes once to the player on enemy or boss defeat!
	if (!bWasAlreadyDead && OwnerCharacter && GetWorld())
	{
		if (FeedbackData && FeedbackData->DeathEffortSFX && !Cast<AAshboundBossCharacter>(OwnerCharacter))
		{
			// Kwang's Paragon death cue is mastered hot; keep it subtle underneath the blade impact!
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), FeedbackData->DeathEffortSFX, OwnerCharacter->GetActorLocation(), 0.08f * SFXVolumeScale, FMath::FRandRange(0.95f, 1.02f), 0.0f, FeedbackData->CombatAttenuation.Get());
		}
		if (!OwnerCharacter->IsPlayerControlled())
		{
			if (AAshboundCharacter* PlayerChar = Cast<AAshboundCharacter>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0)))
			{
				const int32 Reward = Cast<AAshboundBossCharacter>(OwnerCharacter) ? 2500 : 250;
				PlayerChar->AddAshRunes(Reward);
			}
		}
	}

	if (OwnerCharacter)
	{
		if (UCharacterMovementComponent* MoveComp = OwnerCharacter->GetCharacterMovement())
		{
			MoveComp->StopMovementImmediately();
			MoveComp->DisableMovement();
		}
		if (UCapsuleComponent* Cap = OwnerCharacter->GetCapsuleComponent())
		{
			Cap->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		}
		if (!bSkipDefaultDeathMontage)
		{
			UAnimMontage* DieAnim = (FeedbackData && FeedbackData->DeathMontage)
				? FeedbackData->DeathMontage.Get()
				: (FeedbackData ? FeedbackData->DeathblowVictimCollapseMontage.Get() : nullptr);
			if (DieAnim && OwnerCharacter->GetMesh() && OwnerCharacter->GetMesh()->GetAnimInstance())
			{
				OwnerCharacter->GetMesh()->GetAnimInstance()->Montage_Play(DieAnim, 1.0f);
			}
		}
	}
}

void UCombatStateComponent::NotifyResurrected()
{
	RemoveStatusTag(AshboundTags::Status_Dead);
	RemoveStatusTag(AshboundTags::Status_PostureBroken);
	AddStatusTag(AshboundTags::Status_Invulnerable);
	StopAllOwnerMontages(0.15f);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ResurrectInvulnHandle);
		TWeakObjectPtr<UCombatStateComponent> WeakSelf(this);
		World->GetTimerManager().SetTimer(ResurrectInvulnHandle, [WeakSelf]()
		{
			if (WeakSelf.IsValid())
			{
				WeakSelf->RemoveStatusTag(AshboundTags::Status_Invulnerable);
			}
		}, 1.35f, false);
	}
	if (OwnerCharacter)
	{
		if (UCharacterMovementComponent* MoveComp = OwnerCharacter->GetCharacterMovement())
		{
			MoveComp->SetMovementMode(MOVE_Walking);
		}
		if (UCapsuleComponent* Cap = OwnerCharacter->GetCapsuleComponent())
		{
			Cap->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		}
	}
}
