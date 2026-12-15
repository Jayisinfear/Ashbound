#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Combat/AshboundCombatTypes.h"
#include "AshboundAnimNotifies.generated.h"

/**
 * Enables multi-point blade trace sweep on UWeaponTraceComponent across the active swing frames.
 */
UCLASS(meta = (DisplayName = "Ashbound: Weapon Trace"))
class ASHBOUND_API UANS_WeaponTrace : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	FName AttackId = NAME_None;

	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};

/**
 * Allows the attacker to rotate/home smoothly toward their locked target during attack windup.
 */
UCLASS(meta = (DisplayName = "Ashbound: Attack Tracking"))
class ASHBOUND_API UANS_AttackTracking : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float TurnSpeedDegPerSec = 540.0f;

	virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference) override;
};

/**
 * Marks the commit point where tracking stops and a NotifyDanger telegraph is dispatched to the target.
 */
UCLASS(meta = (DisplayName = "Ashbound: Attack Commit"))
class ASHBOUND_API UAN_AttackCommit : public UAnimNotify
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	EPerilousType PerilousType = EPerilousType::None;

	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};

/**
 * Grants dodge i-frames (and optional forward Mikiri window) during the notify state.
 */
UCLASS(meta = (DisplayName = "Ashbound: IFrame Window"))
class ASHBOUND_API UANS_IFrameWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	bool bEnableMikiriWindow = false;

	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};

/**
 * Opens combo-chain and guard-cancel windows late in an attack animation.
 */
UCLASS(meta = (DisplayName = "Ashbound: Combo Cancel Window"))
class ASHBOUND_API UANS_ComboCancelWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};

/**
 * Triggered during a single-character MotionWarped Deathblow montage to collapse/damage the victim.
 */
UCLASS(meta = (DisplayName = "Ashbound: Deathblow Collapse"))
class ASHBOUND_API UAN_DeathblowCollapse : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
