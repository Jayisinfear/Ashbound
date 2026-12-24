#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AshboundHorseMount.generated.h"

class AAshboundCharacter;
class UAnimSequence;
class UBlendSpace1D;
class UMaterialInterface;
class UNiagaraSystem;

/**
 * Elden Ring Torrent-style armored warhorse mount:
 * Summon/Dismiss on [H], smooth momentum gaits (Idle/Walk/Trot/Canter/Gallop),
 * Jump + mid-air Double-Jump w/ golden ember ring, Spirit Spring super-launch,
 * slope pitch alignment, turn banking, mounted left/right cleaves, breakable trampling & safe dismount.
 */
UCLASS()
class ASHBOUND_API AAshboundHorseMount : public ACharacter
{
	GENERATED_BODY()

public:
	AAshboundHorseMount();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Mount")
	void MountRider(AAshboundCharacter* NewRider);

	UFUNCTION(BlueprintCallable, Category = "Mount")
	bool DismountRider(bool bDismissHorse = true, bool bForce = false);

	UFUNCTION(BlueprintPure, Category = "Mount")
	AAshboundCharacter* GetRider() const { return Rider.Get(); }

	UFUNCTION(BlueprintPure, Category = "Mount")
	bool HasRider() const { return Rider.IsValid(); }

	/** Called by AAshboundCharacter input bindings while mounted. */
	void FeedMoveInput(float Right, float Forward, const FRotator& ControlRot);
	void SetGallopHeld(bool bHeld);
	void TriggerMountJump();
	void TriggerMountedSlash(bool bRightSide);
	void TriggerRearFlourish();
	void LaunchFromSpiritSpring(float LaunchZ);

	/** Exposes normalized gait/lean/bob values to UAshboundAnimInstance for realistic rider motion! */
	float GetNormalizedSpeed() const { return FMath::Clamp(GetVelocity().Size2D() / 1120.0f, 0.0f, 1.0f); }
	float GetRiderBankRoll() const { return CurrentBankRoll; }
	float GetRiderLeanPitch() const { return CurrentLeanPitch; }
	float GetRiderGaitBob() const { return GaitBobOffset; }
	bool IsHorseAirborne() const;
	bool IsGalloping() const { return bGallopHeld && GetVelocity().Size2D() > 620.0f; }

private:
	UPROPERTY(Transient) TWeakObjectPtr<AAshboundCharacter> Rider;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimIdle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimWalk;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimTrot;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimCanter;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimGallop;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimJumpStart;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimJumpAir;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimJumpLand;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimRear;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> CurrentClip;
	UPROPERTY(Transient) TObjectPtr<UBlendSpace1D> LocomotionBS;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> HoofDecalMat;
	UPROPERTY(Transient) TObjectPtr<UNiagaraSystem> EmberVFX;
	UPROPERTY(Transient) TObjectPtr<UNiagaraSystem> DustVFX;
	float SmoothedGaitSpeed = 0.0f;
	bool bUsingBlendSpace = false;

	FVector PendingMoveDir = FVector::ZeroVector;
	bool bGallopHeld = false;
	bool bWasAirborne = false;
	bool bSpringProtected = false;
	int32 AirJumpsRemaining = 1;
	float OneShotTimer = 0.0f;
	float HoofTimer = 0.0f;
	float TrampleTimer = 0.0f;
	float MountedSlashCooldown = 0.0f;
	float CurrentBankRoll = 0.0f;
	float CurrentLeanPitch = 0.0f;
	float CurrentSlopePitch = 0.0f;
	float GaitPhase = 0.0f;
	float GaitBobOffset = 0.0f;
	float InputHoldTimer = 0.0f;
	float SlashRecoilTimer = 0.0f;
	float SlashRecoilSide = 1.0f;
	float LastYaw = 0.0f;
	float BaseMeshYaw = 90.0f;
	FVector SavedRiderMeshRelLoc = FVector(0.0f, 0.0f, -96.0f);
	bool bHasSavedRiderMeshLoc = false;
	bool bHidShieldInner = false;
	bool bHidShieldOuter = false;

	void PlayGaitClip(UAnimSequence* Seq, bool bLoop, float Rate = 1.0f);
	void AutoAlignMeshForward();
	void UpdateSlopeAndBank(float DeltaSeconds);
	void UpdateGaitAndHoofsteps(float DeltaSeconds);
	void CheckGallopTrample();
	void SpawnSummonBurst(const FVector& Loc, float Scale = 1.5f);
	void PlayMountedSFX(bool bJump);
};
