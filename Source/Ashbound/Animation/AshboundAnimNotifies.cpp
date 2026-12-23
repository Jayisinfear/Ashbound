#include "Animation/AshboundAnimNotifies.h"
#include "Components/SkeletalMeshComponent.h"
#include "Combat/WeaponTraceComponent.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/AshboundCombatInterfaces.h"
#include "Combat/AshboundGameplayTags.h"
#include "AI/CombatAIComponent.h"

void UANS_WeaponTrace::NotifyBegin(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float TotalDuration,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (UWeaponTraceComponent* TraceComp = Owner->FindComponentByClass<UWeaponTraceComponent>())
		{
			FName EffectiveAttackId = AttackId;
			if (const UCombatStateComponent* StateComp = Owner->FindComponentByClass<UCombatStateComponent>())
			{
				const FName ActiveId = StateComp->GetActiveAttackId();
				if (!ActiveId.IsNone() && ActiveId.ToString().StartsWith(TEXT("Boss_")))
				{
					EffectiveAttackId = ActiveId;
				}
			}
			TraceComp->BeginSwingTrace(EffectiveAttackId, Animation);
		}
	}
}

void UANS_WeaponTrace::NotifyEnd(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (UWeaponTraceComponent* TraceComp = Owner->FindComponentByClass<UWeaponTraceComponent>())
		{
			TraceComp->EndSwingTrace(Animation);
		}
	}
}

void UANS_AttackTracking::NotifyTick(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float FrameDeltaTime,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);
	AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	if (!Owner)
	{
		return;
	}

	UCombatStateComponent* StateComp = Owner->FindComponentByClass<UCombatStateComponent>();
	if (!StateComp || StateComp->IsAttackCommitted())
	{
		return;
	}

	AActor* Target = StateComp->GetCurrentTarget();
	if (!Target)
	{
		return;
	}

	FVector ToTarget = Target->GetActorLocation() - Owner->GetActorLocation();
	ToTarget.Z = 0.0f;
	if (ToTarget.IsNearlyZero())
	{
		return;
	}

	if (TurnSpeedDegPerSec <= 0.0f)
	{
		return;
	}

	const FRotator CurrentRot = Owner->GetActorRotation();
	const FRotator DesiredRot = ToTarget.Rotation();
	const FRotator NewRot = FMath::RInterpConstantTo(CurrentRot, FRotator(0.0f, DesiredRot.Yaw, 0.0f), FrameDeltaTime, TurnSpeedDegPerSec);
	Owner->SetActorRotation(NewRot);
}

void UAN_AttackCommit::Notify(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	if (!Owner)
	{
		return;
	}

	if (UCombatStateComponent* StateComp = Owner->FindComponentByClass<UCombatStateComponent>())
	{
		StateComp->MarkAttackCommitted();
		if (AActor* Target = StateComp->GetCurrentTarget())
		{
			if (Target->GetClass()->ImplementsInterface(UAshboundDangerReceiver::StaticClass()))
			{
				IAshboundDangerReceiver::Execute_NotifyDanger(Target, Owner->GetActorLocation(), Owner, PerilousType);
			}
		}
	}
}

void UANS_IFrameWindow::NotifyBegin(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float TotalDuration,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (UCombatStateComponent* StateComp = Owner->FindComponentByClass<UCombatStateComponent>())
		{
			StateComp->AddStatusTag(AshboundTags::Status_IFrames);
			if (bEnableMikiriWindow)
			{
				StateComp->SetMikiriWindowActive(true);
			}
		}
	}
}

void UANS_IFrameWindow::NotifyEnd(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (UCombatStateComponent* StateComp = Owner->FindComponentByClass<UCombatStateComponent>())
		{
			StateComp->RemoveStatusTag(AshboundTags::Status_IFrames);
			if (bEnableMikiriWindow)
			{
				StateComp->SetMikiriWindowActive(false);
			}
		}
	}
}

void UANS_ComboCancelWindow::NotifyBegin(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float TotalDuration,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (UCombatStateComponent* StateComp = Owner->FindComponentByClass<UCombatStateComponent>())
		{
			StateComp->SetComboWindowOpen(true, Animation);
		}
	}
}

void UANS_ComboCancelWindow::NotifyEnd(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (UCombatStateComponent* StateComp = Owner->FindComponentByClass<UCombatStateComponent>())
		{
			StateComp->SetComboWindowOpen(false, Animation);
		}
	}
}

void UAN_DeathblowCollapse::Notify(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (UCombatStateComponent* StateComp = Owner->FindComponentByClass<UCombatStateComponent>())
		{
			StateComp->ExecutePendingDeathblowCollapse();
		}
	}
}
